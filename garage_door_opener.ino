
/*
 *  Distance measurement with HC-SR04 ultrasonic sensor and Wemos D1 Mini, a web-based server
 *  by author Irwan
 *  published on www.likecircuit.com
 *  version 1.0
 *  
 *  Incorporating Relay Shielf - Blink
 *  
 * Relay Shield transistor closes relay when D1 is HIGH
 */
 
#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <ESP8266WebServer.h>

const char* ssid = "ASIO van";
const char* password = "";

ESP8266WebServer server(80);

// defines pins numbers trigger and echo
const int trigPin = D3;
const int echoPin = D2;
const int relayPin = D1;

// defines variables
long duration;
float distance;
float Mdistance;

const int led = LED_BUILTIN;

void setup(void){
  pinMode(led, OUTPUT);
  pinMode(trigPin, OUTPUT); // Sets the trigPin as an Output
  pinMode(echoPin, INPUT); // Sets the echoPin as an Input
  pinMode(relayPin, OUTPUT);
  digitalWrite(led, 0);
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  Serial.println("");

  // Wait for connection
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  server.on("/", webserver);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("HTTP server started");
}

void loop(void){
  server.handleClient();
}

void distanceData(){
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  
  // Sets the trigPin on HIGH state for 10 micro seconds
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  
  // Reads the echoPin, returns the sound wave travel time in microseconds
  duration = pulseIn(echoPin, HIGH);
  
  // Calculating the distance
  distance= (duration*0.034)/2;
}

void webserver() {
  digitalWrite(relayPin, HIGH); // turn on relay with voltage HIGH
  digitalWrite(led, !digitalRead(led));
  distanceData();
  float rate = distance*0.02;
  String content = "<html> <head> <meta http-equiv='refresh' content='";
  content += rate;
  content += "'> </head><body>";
  content += "<center><h2>The distance is: ";
  content += distance;
  content += " cm </h2></center> </body></html>";
  server.send(200, "text/html", content);
  digitalWrite(relayPin, LOW);  // turn off relay with voltage LOW
}

void handleNotFound(){
  digitalWrite(led, 1);
  String message = "File Not Found\n\n";
  server.send(404, "text/plain", message);
  digitalWrite(led, 0);
}

