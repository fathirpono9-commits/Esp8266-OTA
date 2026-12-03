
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
// PIN CONFIGURATION
// ==========================================

#define LED_PIN D4

#define OLED_SDA D2
#define OLED_SCL D1

#define TOMBOL_MERAH D5
#define TOMBOL_BIRU D6

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

// ==========================================
// OBJECTS
// ==========================================

ESP8266WebServer httpServer(80);
ESP8266HTTPUpdateServer httpUpdater;

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// ==========================================
// SYSTEM VARIABLES
// ==========================================

bool ledState = false;
bool oledReady = false;
bool mdnsStarted = false;
bool previousWiFiState = false;

unsigned long bootTime = 0;
unsigned long lastRefresh = 0;
unsigned long lastWiFiCheck = 0;

const unsigned long refreshInterval = 1000;
const unsigned long wifiCheckInterval = 10000;

// ==========================================
// BUTTON STATE VARIABLES
// No custom struct: avoids Arduino prototype issue
// ==========================================

bool merahLastReading = HIGH;
bool merahStableState = HIGH;
unsigned long merahLastDebounce = 0;

bool biruLastReading = HIGH;
bool biruStableState = HIGH;
unsigned long biruLastDebounce = 0;

// ==========================================
// BUTTON FUNCTION
// ==========================================

bool buttonPressed(
  uint8_t pin,
  bool &lastReading,
  bool &stableState,
  unsigned long &lastDebounce
) {

  bool reading = digitalRead(pin);

  if (reading != lastReading) {
    lastDebounce = millis();
    lastReading = reading;
  }

  if (millis() - lastDebounce >= 40) {

    if (reading != stableState) {

      stableState = reading;

      if (stableState == LOW) {
        return true;
      }

    }

  }

  return false;
}

// ==========================================
// OLED MENU
// ==========================================

const char* menuNames[] = {
  "DASHBOARD",
  "WIFI MONITOR",
  "LED CONTROL",
  "EVENT LOGS",
  "SYSTEM INFO"
};

const int totalPages = 5;

int currentPage = 0;
int logOffset = 0;

// ==========================================
// EVENT LOG SYSTEM
// ==========================================

const int MAX_LOGS = 8;

String eventLog[MAX_LOGS];
int logCount = 0;

void logEvent(String message) {

  Serial.println("[EVENT] " + message);

  for (int i = MAX_LOGS - 1; i > 0; i--) {
    eventLog[i] = eventLog[i - 1];
  }

  eventLog[0] = message;

  if (logCount < MAX_LOGS) {
    logCount++;
  }

  logOffset = 0;
  lastRefresh = 0;
}

// ==========================================
// TIME FORMAT
// ==========================================

String getUptime() {

  unsigned long seconds = (millis() - bootTime) / 1000;

  unsigned long days = seconds / 86400;
  unsigned long hours = (seconds % 86400) / 3600;
  unsigned long minutes = (seconds % 3600) / 60;
  unsigned long secs = seconds % 60;

  char buffer[25];

  snprintf(
    buffer,
    sizeof(buffer),
    "%lud %02lu:%02lu:%02lu",
    days,
    hours,
    minutes,
    secs
  );

  return String(buffer);
}

// ==========================================
// LED CONTROL
// ==========================================

void setLED(bool state) {

  if (ledState == state) {
    return;
  }

  ledState = state;

  digitalWrite(
    LED_PIN,
    ledState ? HIGH : LOW
  );

  logEvent(ledState ? "LED: ON" : "LED: OFF");
}

// ==========================================
// OLED HEADER
// ==========================================

void drawHeader() {

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print(menuNames[currentPage]);

  display.drawLine(
    0, 10, 127, 10,
    SSD1306_WHITE
  );
}

// ==========================================
// PAGE 1: DASHBOARD
// ==========================================

void drawDashboard() {

  drawHeader();

  display.setCursor(0, 14);
  display.print("WiFi: ");

  display.println(
    WiFi.status() == WL_CONNECTED
    ? "CONNECTED"
    : "OFFLINE"
  );

  display.setCursor(0, 24);
  display.print("IP: ");

  if (WiFi.status() == WL_CONNECTED) {
    display.println(WiFi.localIP());
  } else {
    display.println("Not available");
  }

  display.setCursor(0, 34);
  display.print("LED: ");
  display.println(ledState ? "ON" : "OFF");

  display.setCursor(0, 44);
  display.print("UP: ");
  display.println(getUptime());

  display.setCursor(0, 56);
  display.print("MERAH:NEXT BIRU:OK");
}

// ==========================================
// PAGE 2: WIFI MONITOR
// ==========================================

void drawWiFiMonitor() {

  drawHeader();

  display.setCursor(0, 14);
  display.print("SSID: ");
  display.println(ssid);

  display.setCursor(0, 24);
  display.print("STATUS: ");

  display.println(
    WiFi.status() == WL_CONNECTED
    ? "CONNECTED"
    : "DISCONNECTED"
  );

  display.setCursor(0, 34);
  display.print("RSSI: ");

  if (WiFi.status() == WL_CONNECTED) {
    display.print(WiFi.RSSI());
    display.println(" dBm");
  } else {
    display.println("--");
  }

  display.setCursor(0, 44);
  display.print("IP: ");

  if (WiFi.status() == WL_CONNECTED) {
    display.println(WiFi.localIP());
  } else {
    display.println("Unavailable");
  }

  display.setCursor(0, 56);
  display.print("BIRU: RECONNECT");
}

// ==========================================
// PAGE 3: LED CONTROL
// ==========================================

void drawLEDControl() {

  drawHeader();

  display.setTextSize(2);
  display.setCursor(0, 19);

  display.print("LED: ");
  display.println(ledState ? "ON" : "OFF");

  display.setTextSize(1);

  display.setCursor(0, 43);
  display.println("Press BIRU to toggle");

  display.setCursor(0, 56);
  display.println("MERAH: NEXT");
}

// ==========================================
// PAGE 4: EVENT LOGS
// ==========================================

void drawEventLogs() {

  drawHeader();

  display.setCursor(0, 13);
  display.print("Total: ");
  display.print(logCount);

  display.setCursor(82, 13);
  display.print("View:");
  display.print(logOffset + 1);

  for (int i = 0; i < 4; i++) {

    int index = logOffset + i;

    display.setCursor(0, 24 + (i * 9));

    if (index < logCount) {

      String message = eventLog[index];

      if (message.length() > 21) {
        message = message.substring(0, 21);
      }

      display.print(message);

    } else {

      display.print("-");

    }

  }

  display.setCursor(0, 58);
  display.print("BIRU: OLDER LOG");
}

// ==========================================
// PAGE 5: SYSTEM INFO
// ==========================================

void drawSystemInfo() {

  drawHeader();

  display.setCursor(0, 14);
  display.print("CHIP: ESP8266");

  display.setCursor(0, 24);
  display.print("ID: ");
  display.println(ESP.getChipId(), HEX);

  display.setCursor(0, 34);
  display.print("HEAP: ");
  display.print(ESP.getFreeHeap());
  display.println(" B");

  display.setCursor(0, 44);
  display.print("UPTIME: ");
  display.println(getUptime());

  display.setCursor(0, 56);
  display.print("OTA: READY");
}

// ==========================================
// OLED DISPLAY ENGINE
// ==========================================

void drawDisplay() {

  if (!oledReady) return;

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextWrap(false);

  switch (currentPage) {

    case 0:
      drawDashboard();
      break;

    case 1:
      drawWiFiMonitor();
      break;

    case 2:
      drawLEDControl();
      break;

    case 3:
      drawEventLogs();
      break;

    case 4:
      drawSystemInfo();
      break;

  }

  display.display();
}

// ==========================================
// MERAH BUTTON: NEXT PAGE
// ==========================================

void handleMerah() {

  currentPage++;

  if (currentPage >= totalPages) {
    currentPage = 0;
  }

  logEvent(
    "Page: " + String(menuNames[currentPage])
  );

  drawDisplay();
}

// ==========================================
// BIRU BUTTON: SELECT / ACTION
// ==========================================

void handleBiru() {

  switch (currentPage) {

    case 0:

      logEvent("Dashboard selected");
      break;

    case 1:

      if (WiFi.status() != WL_CONNECTED) {
        WiFi.reconnect();
        logEvent("WiFi reconnect request");
      } else {
        logEvent("WiFi check OK");
      }

      break;

    case 2:

      setLED(!ledState);
      break;

    case 3:

      if (logCount > 0) {

        if (logOffset + 1 < logCount) {
          logOffset++;
        } else {
          logOffset = 0;
        }

        // Do not call logEvent here:
        // it would reset logOffset to zero.

      }

      break;

    case 4:

      logEvent("System info checked");
      break;

  }

  drawDisplay();
}

// ==========================================
// WEB ROOT PAGE
// ==========================================

void handleRoot() {

  logEvent("Web page opened");

  String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>

<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>ESP8266 IoT Controller</title>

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

<p>Web LED Controller</p>

<div class="status">
LED: <span id="state">Loading...</span>
</div>

<button class="on"
onclick="controlLED('on')">
TURN ON
</button>

<button class="off"
onclick="controlLED('off')">
TURN OFF
</button>

<p id="message"></p>

<hr>

<p>OLED Interactive Monitor</p>

<p>
<a href="/update">Firmware OTA Update</a>
</p>

</div>

<script>

async function controlLED(action) {

  try {

    const response =
      await fetch('/led/' + action);

    const result = await response.text();

    document.getElementById('message').innerText =
      result;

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

// ==========================================
// WEB LED ON
// ==========================================

void handleLEDOn() {

  setLED(true);

  httpServer.send(
    200,
    "text/plain",
    "LED turned ON"
  );
}

// ==========================================
// WEB LED OFF
// ==========================================

void handleLEDOff() {

  setLED(false);

  httpServer.send(
    200,
    "text/plain",
    "LED turned OFF"
  );
}

// ==========================================
// WEB STATUS
// ==========================================

void handleStatus() {

  String json = "{";

  json += "\"led\":\"";
  json += ledState ? "ON" : "OFF";
  json += "\",";

  json += "\"wifi\":\"";
  json += WiFi.status() == WL_CONNECTED
    ? "CONNECTED"
    : "DISCONNECTED";
  json += "\"";

  json += "}";

  httpServer.send(
    200,
    "application/json",
    json
  );
}

// ==========================================
// WIFI AND MDNS MANAGEMENT
// ==========================================

void manageWiFi() {

  if (millis() - lastWiFiCheck < wifiCheckInterval) {
    return;
  }

  lastWiFiCheck = millis();

  bool wifiConnected = (WiFi.status() == WL_CONNECTED);

  // Log only when WiFi state changes

  if (wifiConnected != previousWiFiState) {

    previousWiFiState = wifiConnected;

    if (wifiConnected) {

      logEvent("WiFi Connected");

    } else {

      logEvent("WiFi Disconnected");
      mdnsStarted = false;

    }

  }

  // Start mDNS after WiFi connects

  if (wifiConnected && !mdnsStarted) {

    mdnsStarted = MDNS.begin("esp8266");

    if (mdnsStarted) {
      logEvent("mDNS Started");
    }

  }

  // Attempt reconnection when disconnected

  if (!wifiConnected) {
    WiFi.reconnect();
  }
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  bootTime = millis();

  // PIN INITIALIZATION

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  pinMode(TOMBOL_MERAH, INPUT_PULLUP);
  pinMode(TOMBOL_BIRU, INPUT_PULLUP);

  // OLED INITIALIZATION

  Wire.begin(OLED_SDA, OLED_SCL);

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  if (oledReady) {

    display.clearDisplay();

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("ESP8266 STARTING");

    display.println();
    display.println("OLED INITIALIZED");

    display.display();

  }

  logEvent("System started");

  // WIFI CONNECTION

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);

  logEvent("Connecting WiFi");

  // Initial connection wait

  unsigned long wifiStart = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - wifiStart < 15000
  ) {

    yield();

  }

  if (WiFi.status() == WL_CONNECTED) {

    previousWiFiState = true;

    logEvent("WiFi Connected");

    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

    // mDNS INITIALIZATION

    mdnsStarted = MDNS.begin("esp8266");

    if (mdnsStarted) {
      logEvent("mDNS Started");
    }

  } else {

    previousWiFiState = false;

    logEvent("WiFi Failed");

  }

  // WEB SERVER ROUTES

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

  Serial.println("========================");
  Serial.println("ESP8266 READY");

  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  Serial.println("WEB: /");
  Serial.println("OTA: /update");

  Serial.println("========================");
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  // mDNS UPDATE

  if (mdnsStarted) {
    MDNS.update();
  }

  // HTTP SERVER

  httpServer.handleClient();

  // WIFI MANAGEMENT

  manageWiFi();

  // RED BUTTON: NEXT PAGE

  if (
    buttonPressed(
      TOMBOL_MERAH,
      merahLastReading,
      merahStableState,
      merahLastDebounce
    )
  ) {

    handleMerah();

  }

  // BLUE BUTTON: SELECT / ACTION

  if (
    buttonPressed(
      TOMBOL_BIRU,
      biruLastReading,
      biruStableState,
      biruLastDebounce
    )
  ) {

    handleBiru();

  }

  // OLED REFRESH

  unsigned long currentMillis = millis();

  if (currentMillis - lastRefresh >= refreshInterval) {

    lastRefresh = currentMillis;

    drawDisplay();

  }

  yield();
}
