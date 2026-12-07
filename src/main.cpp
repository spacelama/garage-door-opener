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

#include <Arduino.h>

#include <NewPing.h>
#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>

#include "Switch.h"
#include "secrets.h"

const char* ssid = "Asio2.4";
const char* host = "shed";

int led_pin = LED_BUILTIN;
int led_range = 100;

String debug = "";

bool otaInProgress = false;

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
const byte trigPin = D3;
const byte echoPin = D2;
const byte relayPin = D1;
const byte buzzerPin = D7;
const byte mainButtonPin = D6;
const byte led = LED_BUILTIN;

// defines variables
long duration;
unsigned long distance_us;
unsigned int distance;
int isopen=0;
String retries_str;

unsigned long when_to_close = 0;

const int max_beep = 10;
unsigned long when_to_beep_off[max_beep] = {0};
unsigned long when_to_beep_on[max_beep] = {0};

unsigned long time_last_closed = 0;
unsigned long time_started_moving = 0;
unsigned long time_to_finish_move = 15000;

ESP8266WebServer server(80);
NewPing sonar(trigPin, echoPin, 200);

Switch mainButton = Switch(mainButtonPin,INPUT_PULLUP,LOW,50,200);  // Switch between a digital pin and GND

/********************************************************
/*  Debug Print                                         *
/********************************************************/
void dbg_printf ( const char *format, ... )
{

    static char sbuf[1400];                                                     // For debug lines
    va_list varArgs;                                                            // For variable number of params

    va_start ( varArgs, format );                                               // Prepare parameters
    vsnprintf ( sbuf, sizeof ( sbuf ), format, varArgs );                       // Format the message
    va_end ( varArgs );                                                         // End of using parameters

    Serial.print ( sbuf );

}


/********************************************************
/*  WiFi Connection Status                              *
/********************************************************/
String connectionStatus ( int which )
{
    switch ( which )
    {
      case WL_CONNECTED:
          return "Connected";
          break;

      case WL_NO_SSID_AVAIL:
          return "Network not availible";
          break;

      case WL_CONNECT_FAILED:
          return "Wrong password";
          break;

      case WL_IDLE_STATUS:
          return "Idle status";
          break;

      case WL_DISCONNECTED:
          return "Disconnected";
          break;

      default:
          return "Unknown";
          break;
    }
}


/********************************************************
/*  Handle WiFi events                                  *
/********************************************************/
void eventWiFi(WiFiEvent_t event) {

    switch(event) {
      case WIFI_EVENT_STAMODE_CONNECTED:
          dbg_printf("[WiFi] %d, Connected\n", event);
          break;

      case WIFI_EVENT_STAMODE_DISCONNECTED:
          dbg_printf("[WiFi] %d, Disconnected - Status %d, %s\n", event, WiFi.status(), connectionStatus( WiFi.status() ).c_str() );
          break;

      case WIFI_EVENT_STAMODE_AUTHMODE_CHANGE:
          dbg_printf("[WiFi] %d, AuthMode Change\n", event);
          break;

      case WIFI_EVENT_STAMODE_GOT_IP:
          dbg_printf("[WiFi] %d, Got IP\n", event);
          break;

      case WIFI_EVENT_STAMODE_DHCP_TIMEOUT:
          dbg_printf("[WiFi] %d, DHCP Timeout\n", event);
          break;

      case WIFI_EVENT_SOFTAPMODE_STACONNECTED:
          dbg_printf("[AP] %d, Client Connected\n", event);
          break;

      case WIFI_EVENT_SOFTAPMODE_STADISCONNECTED:
          dbg_printf("[AP] %d, Client Disconnected\n", event);
          break;

      case WIFI_EVENT_SOFTAPMODE_PROBEREQRECVED:
//      dbg_printf("[AP] %d, Probe Request Recieved\n", event);
          break;
    }

}


bool in_motion() {
    return (time_started_moving &&
            (millis() < time_started_moving + time_to_finish_move));
}

// time = 0 -> turn off
// time < 0 -> turn on
// time > 0 -> turn on then off after time
void beep(int time) {
    Serial.println("beeping");

    // From Do_Re_Mi
//    analogWriteRange(2093); - nope, set by LED
//    analogWrite(buzzerPin, 512);
    if (time != 0) {
        analogWrite(buzzerPin, 100/4);
        ledBright(led_range);
//    digitalWrite(buzzerPin, HIGH);
    }
    if (time > 0) {
        delay(time);
    }
    if (time >= 0) {
        digitalWrite(buzzerPin, LOW);
        ledBright(0);
    }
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
    distance_us = sonar.ping_median(5, 1000); // *0.034/2;

    if (distance_us == NO_ECHO) {
        distance = 1000;
    } else {
        distance = sonar.convert_cm(distance_us);
    }
    ledBright(1);
}

int isOpen() {
    // try up to 5 times - if all 5 times disagree with last reading,
    // then accept it.  Else keep the old reading
    int wasopen = isopen;
    retries_str="";
    for (int i=0;i<10;i++) {
        distanceData();
        if (distance < 30) { // 30cm is the cutoff for sensor distance to door to consider it closed
            isopen = 0;
        } else if (time_last_closed &&
                   (millis() < time_last_closed + time_to_finish_move)) {
            isopen = -1; // unknown, but still open, so tests as true in a simple boolean test
        } else {
            isopen = 1;
        }
        if (retries_str != "") {
            retries_str+=" ";
        }
        retries_str+=distance;
        if (isopen == wasopen) {
            break;
        }
    }
    return isopen;
}

void toggle() {
    if (isOpen()>0) {
        time_last_closed = millis();
    } else {
        time_last_closed = 0;
    }

    Serial.println("toggling opener");
    time_started_moving=millis();
    digitalWrite(relayPin, HIGH); // turn on relay with voltage HIGH
    ledBright(led_range);
    beep(200);
//    delay(200);
    digitalWrite(relayPin, LOW);  // turn off relay with voltage LOW
    ledBright(2);
}

void http_open() {
    String content;
    if (!isOpen()) {
        content = "opening";
        toggle();
        ledRamp(0,0.8*led_range,1000,30);
    } else {
        content = "already opened";
    }
    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
}

void pollButtons() {
    // Read buttons
    mainButton.poll();

    if (mainButton.switched()) {
        Serial.println("main button switched");
    }

    if (mainButton.pushed()) {
        Serial.println("main button pushed");
    }

    if (mainButton.longPress()) {
        Serial.println("main button longPress");
        if (in_motion()) {
            toggle();
            Serial.println("Reversing direction immediately because was still in motion");
            beep(100);
            delay(100);
            beep(100);
            delay(100);
            beep(500);
        } else {
            if (when_to_close) {
                beep(500);
                delay(500);
                beep(500);
                when_to_close=0;
                Serial.println("Cancelled");
            } else {
                if (isOpen()>0) {
                    Serial.println("Waiting 5 seconds before closing");
                    //FIXME: should work out how to turn the light on
                    //without toggling door (and then turn light on
                    //first before closing door).  Or get codes out
                    //about whether door open or closed.  Also work
                    //out how to extend ontime of light
                    long int now=millis();
                    when_to_close = now + 5000;

                    beep(-1);
                    when_to_beep_off[0] = now + 1500;

                    when_to_beep_on [1] = now + 2000;
                    when_to_beep_off[1] = now + 3000;

                    when_to_beep_on [2] = now + 3500;
                    when_to_beep_off[2] = now + 4000;

                    when_to_beep_on [3] = now + 4350;
                    when_to_beep_off[3] = now + 4550;

                    when_to_beep_on [4] = now + 4800;
                    when_to_beep_off[4] = now + 4900;
                } else {
                    toggle();
                    beep(500);
                    Serial.println("Toggled");
                }
            }
        }
    }

    if (mainButton.doubleClick()) {
        Serial.println("main button doubleClick");
    }

    if (mainButton.released()) {
        Serial.println("main button released\n");
    }
}

void http_close() {
    String content;
    if (isOpen()>0) {
        content = "closing";
        toggle();
        ledRamp(0.8*led_range,0,1000,30);
    } else {
        content = "already closed";
    }
    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
}

void http_isopen() {
    String content = String(isOpen());
    content += " # " + String(distance) + " (" + retries_str + ")";
    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
}

void http_distance() {
    distanceData();
    String content = String(distance);
    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
}

void http_toggle() {
    String content;
    if (isOpen()) {
        content = "closing";
    } else {
        content = "opening";
    }
    toggle();
    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
}

void http_when_closed() {
    String content;
    content = String((millis() - time_last_closed)/1000);

    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
}

void http_uptime() {
    String content;
    int uptime = millis()/1000;

    int seconds = uptime;
    int minutes = seconds/60;
    int hours = minutes/60;
    int days = hours/24;

    seconds = seconds % 60;
    minutes = minutes % 60;
    hours = hours % 24;

    // https://www.reddit.com/r/esp8266/wiki/faq
    content = "Uptime: " +  String(uptime) + " (" + String(days) + " days " + String(hours) + ":" + String(minutes) + ":" + String(seconds) + ")\n" + "Memory: " + ESP.getFreeHeap();

    content += debug; debug="";
    server.send(200, "text/html", content+"\n");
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


void setup(void){
    digitalWrite(D8, LOW);  // should be unused, reset pin, assign to known state
    digitalWrite(D4, HIGH); // should be unused, reset pin, assign to known state
//    digitalWrite(D3, HIGH); // should be unused, reset pin, assign to known state -- overridden by sonar


//    pinMode(D3, OUTPUT);
    pinMode(D4, OUTPUT);
    pinMode(D8, OUTPUT);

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
    pinMode(buzzerPin, OUTPUT);

    digitalWrite(D8, LOW);  // unused, reset pin, assign to known state
    pinMode(D8, OUTPUT);

    Serial.begin(115200);
    Serial.println("Booting");

//    WiFi.setAutoConnect(true);  // Autoconnect to last known Wifi on startup
//    WiFi.setAutoReconnect(true);
//    WiFi.onEvent(eventWiFi);      // Handle WiFi event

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
    ArduinoOTA.setPassword(ota_password);

    ArduinoOTA.setHostname(host);
    ArduinoOTA.onStart([]() { // switch off PWM during upgrade (and you want to switch off any other heavy processing too)
            analogWrite(led_pin,0);
            otaInProgress = true;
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
    if (otaInProgress) return; // Stop all other tasks during upload

    // FIXME: do a poll to see whether can ping router.  if can't
    // repeatedly ping, fail over to other access point, and return
    // health data with which AP we are connected to (along with a
    // command trigger to fail over to other AP).  monitor that health
    // data from a central location

    if (when_to_close &&         // yeah, there's 1 in 4 billion
                                 // chance the time to reset is going
                                 // to correspond to the wraparound
                                 // time and we end up doing nothing
        (millis() > when_to_close)) {
        toggle();
        when_to_close=0;
    }
    for (int i=0; i < max_beep; i++) {
        if (when_to_beep_on[i] &&
            (millis() > when_to_beep_on[i])) {
            beep(-1);
            when_to_beep_on[i]=0;
        }
        if (when_to_beep_off[i] &&
            (millis() > when_to_beep_off[i])) {
            beep(0);
            when_to_beep_off[i]=0;
        }
    }

    if (time_started_moving && !in_motion()) {
        Serial.println("Assuming door has stopped moving by now");
        beep(30);
        time_started_moving=0;   // yeah, there's 1 in 4 billion
                                 // chance the time to reset is going
                                 // to correspond to the wraparound
                                 // time and we end up doing nothing
    }
    pollButtons();
}
