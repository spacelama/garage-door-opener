/*
 *  Distance measurement with HC-SR04 ultrasonic sensor and Wemos D1 Mini, a web-based server
 *  by author Irwan
 *  published on www.likecircuit.com
 *  version 1.0
 *  
 *  Incorporating Relay Shield - Blink
 *  and OTA
 *  
 * Relay Shield transistor closes relay when D1 is HIGH
 */
 
#include <NewPing.h>
#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>

const char* ssid = "ASIO van";
const char* password = "";
const char* host = "shed";

int led_pin = LED_BUILTIN;
int led_range = 100;

String debug = ""; 

// https://diarmuid.ie/blog/pwm-exponential-led-fading-on-arduino-or-other-platforms/
float R;

void ledBright(unsigned int val) {
//    debug += "ledBright(" + String(val) + ")<br>";
//    analogWrite(led_pin, led_range-val);
//    debug += "R=" + String(R) + "<br>";
    int brightness = pow (2, (val / R)) - 1;
    // Set the LED output to the calculated brightness
//    debug += "AnalogWrite(" + String(led_range-brightness) + ")<br><br>";
    analogWrite(led_pin, led_range - brightness);

}
void ledRamp(int start, int finish, unsigned int duration, unsigned int steps) {
    for (int i=0;i<steps;i++)
    {
        ledBright(start + (finish-start)*int(i)/int(steps));
        delay(duration/steps);
    }    
}
void ledErrorBlink(unsigned int repeat, unsigned int d1, unsigned int d2) {
    for (int i=0;i<repeat;i++)
    {
        ledBright(led_range);
        delay(d1);
        ledBright(0);
        delay(d2);
    }    
}

// defines pins numbers trigger and echo
const int trigPin = D3;
const int echoPin = D2;
const int relayPin = D1;
const int led = LED_BUILTIN;

// defines variables
long duration;
float distance;
unsigned long timeLastClosed;

ESP8266WebServer server(80);
NewPing sonar(trigPin, echoPin, 200);

void setup(void){
    // Calculate the R variable (only needs to be done once at setup)
    R = (led_range * log10(2))/(log10(led_range));

    pinMode(led_pin, OUTPUT);
    analogWriteRange(led_range);

    /* switch on led */
//    digitalWrite(led_pin, LOW);
    ledRamp(0,led_range,1000,30);

    pinMode(trigPin, OUTPUT); // Sets the trigPin as an Output
    pinMode(echoPin, INPUT); // Sets the echoPin as an Input
    pinMode(relayPin, OUTPUT);

    Serial.begin(115200);
    Serial.println("Booting");

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    Serial.println("");

    while (WiFi.waitForConnectResult() != WL_CONNECTED) {
        Serial.println("Connection Failed! Rebooting...");
        delay(5000);
        ESP.restart();
    }

    Serial.println("");
    Serial.print("Connected to ");
    Serial.println(ssid);
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());

    ledRamp(led_range,0,1000,30);

    server.on("/open",        http_open);
    server.on("/close",       http_close);
    server.on("/isopen",      http_isopen);
    server.on("/distance",    http_distance);
    server.on("/toggle",      http_toggle);

    server.on("/when_closed", http_when_closed);
    server.on("/uptime",      http_uptime);

    server.onNotFound(handleNotFound);
    server.begin();
    Serial.println("HTTP server started");
    
    ledRamp(0,led_range,80,30);

    // Port defaults to 8266
    // ArduinoOTA.setPort(8266);

    // No authentication by default
    ArduinoOTA.setPassword((const char *)"");

    ArduinoOTA.setHostname(host);
    ArduinoOTA.onStart([]() { // switch off PWM during upgrade
            analogWrite(led_pin,0);
        });

    ArduinoOTA.onEnd([]() { // do a fancy thing with our board led at end
            ledRamp(0,0.8*led_range,1000,30);
            ledRamp(0,0.8*led_range,1000,30);
            ledRamp(0.8*led_range,0,2000,30);
        });
    ArduinoOTA.onProgress([](unsigned long int progress, unsigned long int total) {
//            debug += "ArduinoOTA.onProgress(" + String(progress) + ", " + String(total) + ")<br><br>";

            Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
            ledBright(progress / (total/ led_range));
//            ledBright(progress % led_range);
        });
    ArduinoOTA.onError([](ota_error_t error) {
            Serial.printf("Error[%u]: ", error);
            if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
            else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
            else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
            else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
            else if (error == OTA_END_ERROR) Serial.println("End Failed");
            ledErrorBlink(10, 500,200); 
            ESP.restart();
        });

    /* setup the OTA server */
    ArduinoOTA.begin();

    Serial.println("Ready");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());

    ledBright(1);
}

void loop(void){
    server.handleClient();
    ArduinoOTA.handle();
}

void distanceData(){
/*    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
  
    // Sets the trigPin on HIGH state for 10 micro seconds
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
  
    // Reads the echoPin, returns the sound wave travel time in microseconds
    duration = pulseIn(echoPin, HIGH);
  
    // Calculating the distance
    distance= (duration*0.034)/2;
    */
    ledBright(led_range);
    distance = sonar.ping_median(5)*0.034/2;
    if (distance < 1) {
        distance = 1000;
    }
    ledBright(1);
}

int isOpen() {
    distanceData();
    int content;
    if (distance < 30) { // 30cm is the cutoff for sensor distance to door to consider it closed
        content = 0;
    } else if (millis()/1000 <= timeLastClosed + 20) { // 10 seconds delay before start closing + 10 seconds duration to close
        content = -1; // unknown, but still open, so tests as true in a simple boolean test
    } else {
        content = 1;
    }
    return content;
}

void toggle() {
    digitalWrite(relayPin, HIGH); // turn on relay with voltage HIGH
    ledBright(led_range);

    delay(200);

    digitalWrite(relayPin, LOW);  // turn off relay with voltage LOW
    ledBright(2);
}


void http_open() {
    String content;
    if (!isOpen()) {
        timeLastClosed = 0;
        content = "opening";
        toggle();
        ledRamp(0,0.8*led_range,1000,30);
    } else {
        content = "already opened";
    }
    content += debug; debug="";
    server.send(200, "text/html", content);
}

void http_close() {
    String content;
    if (isOpen()>0) {
        timeLastClosed = millis()/1000;
        content = "closing";
        toggle();
        ledRamp(0.8*led_range,0,1000,30);
    } else {
        content = "already closed";
    }        
    content += debug; debug="";
    server.send(200, "text/html", content);
}

void http_isopen() {
    String content = String(isOpen());
    content += debug; debug="";
    server.send(200, "text/html", content);
}

void http_distance() {
    distanceData();
    String content = String(distance);
    content += debug; debug="";
    server.send(200, "text/html", content);
}

void http_toggle() {
    String content;
    if (isOpen()) {
        timeLastClosed = millis()/1000;
        content = "closing";
    } else {
        timeLastClosed = 0;
        content = "opening";
    }
    toggle();
    content += debug; debug="";
    server.send(200, "text/html", content);
}

void http_when_closed() {
    String content;
    content = String(timeLastClosed);

    content += debug; debug="";
    server.send(200, "text/html", content);
}

void http_uptime() {
    String content;
    content = String(millis()/1000);

    content += debug; debug="";
    server.send(200, "text/html", content);
}

/* void webserver() { */
/*     digitalWrite(relayPin, HIGH); // turn on relay with voltage HIGH */
/*     digitalWrite(led, !digitalRead(led)); */
/*     distanceData(); */
/*     float rate = distance*0.02; */
/*     String content = "<html> <head> <meta http-equiv='refresh' content='"; */
/*     content += rate; */
/*     content += "'> </head><body>"; */
/*     content += "<center><h2>The distance is: "; */
/*     content += distance; */
/*     content += " cm </h2></center> </body></html>"; */
/*     server.send(200, "text/html", content); */
/*     delay(100); */
/*     digitalWrite(relayPin, LOW);  // turn off relay with voltage LOW */
/* } */

void handleNotFound(){
    digitalWrite(led, 1);
    String message = "File Not Found\n\n";
    server.send(404, "text/plain", message);
    digitalWrite(led, 0);
}

