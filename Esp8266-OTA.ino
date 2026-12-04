
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266mDNS.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==========================================
// WIFI CONFIGURATION
// ==========================================

const char* ssid = "Rt2";
const char* password = "0727712222";

// ==========================================
// WEB SERVER & OTA
// ==========================================

ESP8266WebServer httpServer(80);
ESP8266HTTPUpdateServer httpUpdater;

bool mdnsStarted = false;

// ==========================================
// OLED CONFIGURATION
// ==========================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

bool oledReady = false;

// ==========================================
// PIN CONFIGURATION
// ==========================================

#define TRIG_PIN D7
#define ECHO_PIN D0

#define LED_PIN D4

#define NEXT_BUTTON D5
#define SELECT_BUTTON D6

// ==========================================
// SYSTEM SETTINGS
// ==========================================

float distanceCM = -1;

int alertLimit = 20;
int currentPage = 0;

bool ledState = false;

unsigned long previousMeasure = 0;
unsigned long previousDisplay = 0;
unsigned long previousBlink = 0;
unsigned long previousWiFiCheck = 0;

const unsigned long measureInterval = 150;
const unsigned long displayInterval = 250;
const unsigned long blinkInterval = 250;

unsigned long bootTime;

// ==========================================
// BUTTON VARIABLES
// ==========================================

bool lastNextState = HIGH;
bool lastSelectState = HIGH;

bool nextPressed = false;
bool selectPressed = false;

unsigned long nextDebounce = 0;
unsigned long selectDebounce = 0;

const unsigned long debounceDelay = 50;

// ==========================================
// EVENT LOGS
// ==========================================

String logs[6];
int logIndex = 0;
int logCount = 0;

void addLog(String message) {

  logs[logIndex] =
    "[" + String((millis() - bootTime) / 1000) +
    "s] " + message;

  logIndex = (logIndex + 1) % 6;

  if (logCount < 6) logCount++;

  Serial.println(message);
}

// ==========================================
// DISTANCE MEASUREMENT
// ==========================================

void measureDistance() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(
    ECHO_PIN,
    HIGH,
    25000UL
  );

  if (duration == 0) {
    distanceCM = -1;
  } else {
    distanceCM = duration * 0.0343 / 2.0;
  }
}

// ==========================================
// PARKING STATUS
// ==========================================

String getParkingStatus() {

  if (distanceCM < 0) {
    return "NO ECHO";
  }

  if (distanceCM <= alertLimit) {
    return "WARNING";
  }

  return "SAFE";
}

// ==========================================
// LED CONTROL
// ==========================================

void updateLED(unsigned long now) {

  bool warning =
    distanceCM >= 0 &&
    distanceCM <= alertLimit;

  if (!warning) {

    ledState = false;
    digitalWrite(LED_PIN, LOW);

    return;
  }

  if (now - previousBlink >= blinkInterval) {

    previousBlink = now;

    ledState = !ledState;

    digitalWrite(
      LED_PIN,
      ledState ? HIGH : LOW
    );
  }
}

// ==========================================
// BUTTON CONTROL
// ==========================================

void updateButtons(unsigned long now) {

  bool nextState = digitalRead(NEXT_BUTTON);

  if (nextState != lastNextState) {
    nextDebounce = now;
  }

  if (now - nextDebounce > debounceDelay) {

    if (nextState == LOW && !nextPressed) {

      currentPage = (currentPage + 1) % 3;

      addLog("OLED page changed");

      nextPressed = true;
    }

    if (nextState == HIGH) {
      nextPressed = false;
    }
  }

  lastNextState = nextState;

  bool selectState = digitalRead(SELECT_BUTTON);

  if (selectState != lastSelectState) {
    selectDebounce = now;
  }

  if (now - selectDebounce > debounceDelay) {

    if (selectState == LOW && !selectPressed) {

      alertLimit =
        (alertLimit == 20) ? 30 : 20;

      addLog(
        "Alert limit changed to " +
        String(alertLimit) + " cm"
      );

      selectPressed = true;
    }

    if (selectState == HIGH) {
      selectPressed = false;
    }
  }

  lastSelectState = selectState;
}

// ==========================================
// OLED HEADER
// ==========================================

void oledHeader(String title) {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.println(title);

  display.drawLine(
    0, 11, 127, 11,
    SSD1306_WHITE
  );
}

// ==========================================
// OLED PAGE 1
// ==========================================

void pageDashboard() {

  oledHeader("SMART PARKING V2");

  display.setCursor(0, 16);
  display.println("DISTANCE:");

  display.setTextSize(2);
  display.setCursor(0, 27);

  if (distanceCM < 0) {
    display.println("NO ECHO");
  } else {
    display.print(distanceCM, 1);
    display.println("cm");
  }

  display.setTextSize(1);
  display.setCursor(0, 49);

  display.print("STATUS: ");
  display.println(getParkingStatus());

  display.setCursor(0, 58);
  display.print("Limit: ");
  display.print(alertLimit);
  display.println(" cm");

  display.display();
}

// ==========================================
// OLED PAGE 2
// ==========================================

void pageSystem() {

  oledHeader("SYSTEM INFORMATION");

  display.setCursor(0, 17);
  display.print("WiFi: ");

  display.println(
    WiFi.status() == WL_CONNECTED
      ? "CONNECTED"
      : "DISCONNECTED"
  );

  display.setCursor(0, 29);
  display.print("IP: ");

  if (WiFi.status() == WL_CONNECTED) {
    display.println(WiFi.localIP());
  } else {
    display.println("Unavailable");
  }

  display.setCursor(0, 41);
  display.print("Heap: ");
  display.print(ESP.getFreeHeap());
  display.println(" B");

  display.setCursor(0, 53);
  display.print("Uptime: ");
  display.print((millis() - bootTime) / 1000);
  display.println("s");

  display.display();
}

// ==========================================
// OLED PAGE 3
// ==========================================

void pageLogs() {

  oledHeader("EVENT LOGS");

  if (logCount == 0) {

    display.setCursor(0, 25);
    display.println("No events yet");

  } else {

    for (int i = 0; i < logCount; i++) {

      int index =
        (logIndex - logCount + i + 6) % 6;

      display.setCursor(0, 15 + i * 8);

      display.println(logs[index]);
    }
  }

  display.display();
}

// ==========================================
// OLED PAGE MANAGER
// ==========================================

void updateOLED() {

  if (!oledReady) return;

  switch (currentPage) {

    case 0:
      pageDashboard();
      break;

    case 1:
      pageSystem();
      break;

    case 2:
      pageLogs();
      break;
  }
}

// ==========================================
// WEB DASHBOARD
// ==========================================

void handleRoot() {

  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">

<title>Smart Parking V2</title>

<style>

body {
  margin: 0;
  padding: 20px;
  background: #0b1220;
  color: white;
  font-family: Arial;
  text-align: center;
}

.container {
  max-width: 500px;
  margin: auto;
}

.card {
  background: #172337;
  border: 1px solid #293b54;
  border-radius: 16px;
  padding: 25px;
  margin: 15px 0;
}

.distance {
  font-size: 52px;
  font-weight: bold;
  margin: 20px;
}

.status {
  font-size: 22px;
  font-weight: bold;
}

.safe { color: #22c55e; }
.warning { color: #ef4444; }

button {
  padding: 12px 20px;
  border: 0;
  border-radius: 9px;
  background: #2563eb;
  color: white;
  margin: 5px;
}

a { color: #38bdf8; }

pre {
  white-space: pre-wrap;
  text-align: left;
  font-size: 12px;
}

</style>
</head>

<body>

<div class="container">

<h2>SMART PARKING V2</h2>
<p>ESP8266 IoT MONITOR</p>

<div class="card">

  <p>LIVE DISTANCE</p>

  <div class="distance" id="distance">
    -- cm
  </div>

  <div class="status" id="status">
    LOADING...
  </div>

  <p id="limit">Alert Limit: -- cm</p>

</div>

<div class="card">

  <h3>System Information</h3>

  <p>WiFi: <b id="wifi">--</b></p>
  <p>IP: <b id="ip">--</b></p>
  <p>Signal: <b id="rssi">--</b></p>
  <p>Uptime: <b id="uptime">--</b></p>
  <p>Free Heap: <b id="heap">--</b></p>

</div>

<div class="card">

  <h3>Alert Configuration</h3>

  <button onclick="setLimit(20)">20 CM</button>
  <button onclick="setLimit(30)">30 CM</button>

</div>

<div class="card">

  <h3>Event Logs</h3>

  <pre id="logs">Loading...</pre>

</div>

<p>
  <a href="/update">OPEN WEB OTA UPDATER</a>
</p>

</div>

<script>

async function refreshData() {

  try {

    const response = await fetch('/status');
    const d = await response.json();

    document.getElementById('distance').textContent =
      d.distance < 0 ? 'NO ECHO' : d.distance + ' cm';

    const status = document.getElementById('status');

    status.textContent = d.status;

    status.className = 'status ' +
      (d.status === 'SAFE' ? 'safe' : 'warning');

    document.getElementById('limit').textContent =
      'Alert Limit: ' + d.limit + ' cm';

    document.getElementById('wifi').textContent = d.wifi;
    document.getElementById('ip').textContent = d.ip;
    document.getElementById('rssi').textContent = d.rssi + ' dBm';
    document.getElementById('uptime').textContent = d.uptime;
    document.getElementById('heap').textContent = d.heap + ' bytes';

    const logs = await fetch('/events');

    document.getElementById('logs').textContent =
      await logs.text();

  } catch(e) {

    document.getElementById('status').textContent =
      'CONNECTION LOST';

  }
}

async function setLimit(value) {

  await fetch('/limit?value=' + value);

  refreshData();
}

refreshData();

setInterval(refreshData, 1000);

</script>

</body>
</html>
)rawliteral";

  httpServer.send(200, "text/html", html);
}

// ==========================================
// WEB STATUS API
// ==========================================

void handleStatus() {

  String json = "{";

  json += "\"distance\":";
  json += String(distanceCM, 1);

  json += ",\"limit\":";
  json += String(alertLimit);

  json += ",\"status\":\"";
  json += getParkingStatus();
  json += "\"";

  json += ",\"wifi\":\"";
  json += WiFi.status() == WL_CONNECTED
    ? "CONNECTED"
    : "DISCONNECTED";
  json += "\"";

  json += ",\"ip\":\"";
  json += WiFi.status() == WL_CONNECTED
    ? WiFi.localIP().toString()
    : "Unavailable";
  json += "\"";

  json += ",\"rssi\":";
  json += WiFi.status() == WL_CONNECTED
    ? String(WiFi.RSSI())
    : "0";

  json += ",\"uptime\":\"";
  json += String((millis() - bootTime) / 1000);
  json += "s\"";

  json += ",\"heap\":";
  json += String(ESP.getFreeHeap());

  json += "}";

  httpServer.send(
    200,
    "application/json",
    json
  );
}

// ==========================================
// WEB ALERT LIMIT
// ==========================================

void handleLimit() {

  if (httpServer.hasArg("value")) {

    int value = httpServer.arg("value").toInt();

    if (value == 20 || value == 30) {

      alertLimit = value;

      addLog(
        "Web alert limit changed: " +
        String(alertLimit)
      );
    }
  }

  httpServer.send(200, "text/plain", "OK");
}

// ==========================================
// WEB EVENT LOGS
// ==========================================

void handleEvents() {

  String output = "";

  for (int i = 0; i < logCount; i++) {

    int index =
      (logIndex - logCount + i + 6) % 6;

    output += logs[index] + "\n";
  }

  httpServer.send(200, "text/plain", output);
}

// ==========================================
// WIFI CONNECTION
// ==========================================

void connectWiFi() {

  WiFi.mode(WIFI_STA);

  WiFi.begin(ssid, password);

  unsigned long start = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - start < 20000
  ) {
    yield();
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi connected");

    Serial.println(WiFi.localIP());

    addLog("WiFi connected");

  } else {

    addLog("WiFi connection failed");
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  bootTime = millis();

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(LED_PIN, OUTPUT);

  pinMode(NEXT_BUTTON, INPUT_PULLUP);
  pinMode(SELECT_BUTTON, INPUT_PULLUP);

  digitalWrite(TRIG_PIN, LOW);
  digitalWrite(LED_PIN, LOW);

  // OLED
  Wire.begin(D2, D1);

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  if (oledReady) {

    display.clearDisplay();

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("SMART PARKING V2");

    display.println();
    display.println("Starting...");

    display.display();
  }

  // WIFI
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long wifiStart = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - wifiStart < 20000
  ) {
    yield();
  }

  // mDNS
  if (WiFi.status() == WL_CONNECTED) {

    mdnsStarted = MDNS.begin("esp8266");

    if (mdnsStarted) {
      MDNS.addService("http", "tcp", 80);
    }
  }

  // WEB OTA
  httpUpdater.setup(&httpServer);

  // DASHBOARD
  httpServer.on("/", handleRoot);

  httpServer.on("/status", handleStatus);
  httpServer.on("/limit", handleLimit);
  httpServer.on("/events", handleEvents);

  // START SERVER
  httpServer.begin();

  addLog("HTTP server started");

  Serial.println("SMART PARKING V2 READY");

  if (WiFi.status() == WL_CONNECTED) {

    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());

    Serial.println("OTA: http://esp8266.local/update");
  }
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  MDNS.update();

  httpServer.handleClient();

  unsigned long now = millis();

  // WiFi reconnect
  if (
    WiFi.status() != WL_CONNECTED &&
    now - previousWiFiCheck >= 10000
  ) {

    previousWiFiCheck = now;

    WiFi.begin(ssid, password);
  }

  // mDNS recovery
  if (
    WiFi.status() == WL_CONNECTED &&
    !mdnsStarted
  ) {

    mdnsStarted = MDNS.begin("esp8266");

    if (mdnsStarted) {
      MDNS.addService("http", "tcp", 80);
    }
  }

  // Distance
  if (
    now - previousMeasure >= measureInterval
  ) {

    previousMeasure = now;

    measureDistance();
  }

  // LED
  updateLED(now);

  // Buttons
  updateButtons(now);

  // OLED
  if (
    now - previousDisplay >= displayInterval
  ) {

    previousDisplay = now;

    updateOLED();
  }

  yield();
}
