
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266mDNS.h>

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// =====================================
// WIFI CONFIGURATION
// =====================================

const char* ssid = "Rt2";
const char* password = "0727712222";

// =====================================
// PIN CONFIGURATION
// =====================================

#define LED_PIN D4

#define OLED_SDA D2
#define OLED_SCL D1

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

// =====================================
// OBJECTS
// =====================================

ESP8266WebServer httpServer(80);
ESP8266HTTPUpdateServer httpUpdater;

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// =====================================
// VARIABLES
// =====================================

bool ledState = false;
bool mdnsStarted = false;
bool oledReady = false;

unsigned long lastRefresh = 0;

const unsigned long refreshInterval = 1000;

String eventLog[5];

// =====================================
// OLED EVENT MONITOR
// =====================================

void drawDisplay() {

  if (!oledReady) return;

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.println("ESP8266 MONITOR");

  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 14);
  display.print("WiFi: ");

  if (WiFi.status() == WL_CONNECTED) {
    display.println("CONNECTED");
  } else {
    display.println("DISCONNECTED");
  }

  display.setCursor(0, 24);
  display.print("LED: ");
  display.println(ledState ? "ON" : "OFF");

  display.drawLine(0, 34, 127, 34, SSD1306_WHITE);

  display.setCursor(0, 37);
  display.println("EVENT LOG:");

  for (int i = 0; i < 3; i++) {

    display.setCursor(0, 47 + (i * 8));

    display.println(eventLog[i]);
  }

  display.display();
}

// =====================================
// EVENT LOGGER
// =====================================

void logEvent(String message) {

  Serial.println("[EVENT] " + message);

  for (int i = 4; i > 0; i--) {
    eventLog[i] = eventLog[i - 1];
  }

  eventLog[0] = message;

  drawDisplay();
}

// =====================================
// LED CONTROL
// =====================================

void setLED(bool state) {

  if (ledState == state) {
    return;
  }

  ledState = state;

  digitalWrite(LED_PIN, ledState ? HIGH : LOW);

  if (ledState) {
    logEvent("LED: ON");
  } else {
    logEvent("LED: OFF");
  }
}

// =====================================
// WEB PAGE
// =====================================

void handleRoot() {

  logEvent("Web page opened");

  String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">

<title>ESP8266 Controller</title>

<style>

body {
  background: #101827;
  color: white;
  font-family: Arial;
  text-align: center;
  padding: 25px;
}

.container {
  max-width: 400px;
  margin: auto;
  background: #1e293b;
  padding: 25px;
  border-radius: 15px;
}

button {
  width: 100%;
  padding: 17px;
  margin: 10px 0;
  border: none;
  border-radius: 10px;
  font-size: 18px;
  color: white;
  cursor: pointer;
}

.on {
  background: #16a34a;
}

.off {
  background: #dc2626;
}

.status {
  font-size: 22px;
  margin: 20px;
}

a {
  color: #60a5fa;
}

</style>
</head>

<body>

<div class="container">

<h2>ESP8266 IoT</h2>

<p>LED Web Controller</p>

<div class="status">
LED: <span id="state">Loading...</span>
</div>

<button class="on" onclick="controlLED('on')">
TURN ON
</button>

<button class="off" onclick="controlLED('off')">
TURN OFF
</button>

<p id="message"></p>

<hr>

<p>ESP8266 OLED Event Monitor</p>

<p>
<a href="/update">Firmware OTA Update</a>
</p>

</div>

<script>

async function controlLED(action) {

  try {

    const response = await fetch('/led/' + action);

    const result = await response.text();

    document.getElementById('message').innerText = result;

    updateStatus();

  } catch(error) {

    document.getElementById('message').innerText =
      'Connection error';

  }

}

async function updateStatus() {

  try {

    const response = await fetch('/status');

    const data = await response.json();

    document.getElementById('state').innerText =
      data.led;

  } catch(error) {

    document.getElementById('state').innerText =
      'Unknown';

  }

}

updateStatus();

setInterval(updateStatus, 2000);

</script>

</body>
</html>
)rawliteral";

  httpServer.send(200, "text/html", page);
}

// =====================================
// LED ON ROUTE
// =====================================

void handleLEDOn() {

  setLED(true);

  httpServer.send(200, "text/plain", "LED turned ON");
}

// =====================================
// LED OFF ROUTE
// =====================================

void handleLEDOff() {

  setLED(false);

  httpServer.send(200, "text/plain", "LED turned OFF");
}

// =====================================
// STATUS ROUTE
// =====================================

void handleStatus() {

  String json = "{";

  json += "\"led\":\"";
  json += ledState ? "ON" : "OFF";
  json += "\"";

  json += "}";

  httpServer.send(200, "application/json", json);
}

// =====================================
// SETUP
// =====================================

void setup() {

  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);

  // OLED INITIALIZATION

  Wire.begin(OLED_SDA, OLED_SCL);

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  if (oledReady) {

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);

    display.println("ESP8266 STARTING");
    display.display();

  }

  logEvent("System started");

  // WIFI CONNECTION

  WiFi.mode(WIFI_STA);

  WiFi.begin(ssid, password);

  logEvent("Connecting WiFi");

  unsigned long wifiStart = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - wifiStart < 15000
  ) {

    yield();

  }

  if (WiFi.status() == WL_CONNECTED) {

    logEvent("WiFi Connected");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

  } else {

    logEvent("WiFi Failed");

  }

  // mDNS

  if (WiFi.status() == WL_CONNECTED) {

    mdnsStarted = MDNS.begin("esp8266");

    if (mdnsStarted) {
      logEvent("mDNS Started");
    } else {
      logEvent("mDNS Failed");
    }

  }

  // WEB ROUTES

  httpServer.on("/", handleRoot);

  httpServer.on("/led/on", handleLEDOn);

  httpServer.on("/led/off", handleLEDOff);

  httpServer.on("/status", handleStatus);

  // WEB OTA UPDATER

  httpUpdater.setup(&httpServer);

  // START HTTP SERVER

  httpServer.begin();

  logEvent("Web Server Ready");

  drawDisplay();

  Serial.println("======================");
  Serial.println("ESP8266 READY");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  Serial.println("OTA: /update");
  Serial.println("======================");

}

// =====================================
// LOOP
// =====================================

void loop() {

  MDNS.update();

  httpServer.handleClient();

  // NON-BLOCKING DISPLAY REFRESH

  unsigned long currentMillis = millis();

  if (currentMillis - lastRefresh >= refreshInterval) {

    lastRefresh = currentMillis;

    drawDisplay();

  }

  yield();

}
