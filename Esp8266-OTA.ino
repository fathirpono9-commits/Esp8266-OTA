#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266mDNS.h>

const char* ssid = "Rt2";
const char* password = "0727712222";

ESP8266WebServer httpServer(80);
ESP8266HTTPUpdateServer httpUpdater;

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH); // Matikan LED di awal (Active LOW pada ESP8266)

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  MDNS.begin("esp8266");

  // Halaman utama tombol kontrol LED
  httpServer.on("/", []() {
    String html = "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head>";
    html += "<body style='font-family:sans-serif; text-align:center; margin-top:60px; background:#121212; color:white;'>";
    html += "<h2>Kontrol LED Board ESP8266</h2>";
    html += "<p><a href='/on'><button style='width:220px; padding:18px; font-size:18px; background:#22c55e; color:white; border:none; border-radius:10px;'>NYALAKAN LED</button></a></p>";
    html += "<p><a href='/off'><button style='width:220px; padding:18px; font-size:18px; background:#ef4444; color:white; border:none; border-radius:10px;'>MATIKAN LED</button></a></p>";
    html += "<br><hr style='border-color:#333;'><p><a href='/update' style='color:#60a5fa;'>Update Program Baru (OTA)</a></p>";
    html += "</body></html>";
    httpServer.send(200, "text/html", html);
  });

  // Perintah menyalakan LED
  httpServer.on("/on", []() {
    digitalWrite(LED_BUILTIN, LOW); // LOW = LED nyala
    httpServer.sendHeader("Location", "/");
    httpServer.send(303);
  });

  // Perintah mematikan LED
  httpServer.on("/off", []() {
    digitalWrite(LED_BUILTIN, HIGH); // HIGH = LED mati
    httpServer.sendHeader("Location", "/");
    httpServer.send(303);
  });

  // Fitur OTA tetap aktif
  httpUpdater.setup(&httpServer);
  httpServer.begin();
}

void loop() {
  MDNS.update();
  httpServer.handleClient();
}
