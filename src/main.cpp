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
#include "template.h"
#include <WiFiClient.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>

#include "Switch.h"

#ifndef GIT_VERSION
#define GIT_VERSION "unknown"
#endif

String CODE_VERSION = GIT_VERSION;

int led_pin = LED_BUILTIN;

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

// FIXME: tune this for the new door
unsigned long time_to_finish_move = 15000;

ESP8266WebServer server(80);
NewPing sonar(trigPin, echoPin, 200);

Switch mainButton = Switch(mainButtonPin,INPUT_PULLUP,LOW,50,200);  // Switch between a digital pin and GND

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

String http_uptime_stub() {
    return "";
}

void http_start_stub() {
    server.on("/",            http_isopen);
    server.on("/open",        http_open);
    server.on("/close",       http_close);
    server.on("/isopen",      http_isopen);
    server.on("/distance",    http_distance);
    server.on("/toggle",      http_toggle);

    server.on("/when_closed", http_when_closed);
}

void setup_stub() {
    pinMode(trigPin, OUTPUT); // Sets the trigPin as an Output
    pinMode(echoPin, INPUT); // Sets the echoPin as an Input
    pinMode(relayPin, OUTPUT);
    pinMode(buzzerPin, OUTPUT);
}

void loop_stub(){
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
