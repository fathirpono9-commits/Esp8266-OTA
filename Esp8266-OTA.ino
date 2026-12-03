#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266mDNS.h>

const char* ssid = "Rt2";
const char* password = "0727712222";

ESP8266WebServer httpServer(80);
ESP8266HTTPUpdateServer httpUpdater;

const int ledPin = D4; // Pin D4 (GPIO 2)

void setup() {
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW); // Matikan LED fisik di awal

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  MDNS.begin("esp8266");

  // Halaman web kontrol LED fisik
  httpServer.on("/", []() {
    String html = "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head>";
    html += "<body style='font-family:sans-serif; text-align:center; margin-top:60px; background:#121212; color:white;'>";
    html += "<h2>Kontrol LED Fisik (Pin D4)</h2>";
    html += "<p><a href='/on'><button style='width:220px; padding:18px; font-size:18px; background:#22c55e; color:white; border:none; border-radius:10px;'>NYALAKAN LED</button></a></p>";
    html += "<p><a href='/off'><button style='width:220px; padding:18px; font-size:18px; background:#ef4444; color:white; border:none; border-radius:10px;'>MATIKAN LED</button></a></p>";
    html += "<br><hr style='border-color:#333;'><p><a href='/update' style='color:#60a5fa;'>Update Program Baru (OTA)</a></p>";
    html += "</body></html>";
    httpServer.send(200, "text/html", html);
  });

  // Perintah menyalakan LED fisik
  httpServer.on("/on", []() {
    digitalWrite(ledPin, HIGH); // HIGH = LED fisik nyala
    httpServer.sendHeader("Location", "/");
    httpServer.send(303);
  });

  // Perintah mematikan LED fisik
  httpServer.on("/off", []() {
    digitalWrite(ledPin, LOW); // LOW = LED fisik mati
    httpServer.sendHeader("Location", "/");
    httpServer.send(303);
  });

  httpUpdater.setup(&httpServer);
  httpServer.begin();
}

void loop() {
  MDNS.update();
  httpServer.handleClient();
}
