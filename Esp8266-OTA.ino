//1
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
// SERVER & OTA
// =====================================

ESP8266WebServer httpServer(80);
ESP8266HTTPUpdateServer httpUpdater;

// =====================================
// OLED CONFIGURATION
// =====================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// =====================================
// PIN CONFIGURATION
// =====================================

// OLED:
// SDA = D2
// SCL = D1

#define LED_PIN D4

#define NEXT_BUTTON D5
#define SELECT_BUTTON D6

#define TRIG_PIN D7
#define ECHO_PIN D0

// =====================================
// SYSTEM VARIABLES
// =====================================

float distanceCM = -1;

int alertLimit = 20;
int displayPage = 0;

bool ledState = false;
bool lastNextState = HIGH;
bool lastSelectState = HIGH;

bool mdnsStarted = false;

unsigned long previousMeasure = 0;
unsigned long previousDisplay = 0;
unsigned long previousBlink = 0;

unsigned long nextDebounce = 0;
unsigned long selectDebounce = 0;

const unsigned long measureInterval = 150;
const unsigned long displayInterval = 250;
const unsigned long blinkInterval = 250;
const unsigned long debounceDelay = 50;

// =====================================
// DISTANCE SENSOR
// =====================================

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

// =====================================
// LED WARNING SYSTEM
// =====================================

void updateLED(unsigned long currentMillis) {

  bool warning =
    distanceCM > 0 &&
    distanceCM <= alertLimit;

  if (!warning) {
    ledState = false;
    digitalWrite(LED_PIN, LOW);
    return;
  }

  if (currentMillis - previousBlink >= blinkInterval) {

    previousBlink = currentMillis;

    ledState = !ledState;

    digitalWrite(
      LED_PIN,
      ledState ? HIGH : LOW
    );
  }
}

// =====================================
// BUTTON SYSTEM
// =====================================

void updateButtons(unsigned long currentMillis) {

  bool nextState = digitalRead(NEXT_BUTTON);

  if (nextState != lastNextState) {
    nextDebounce = currentMillis;
  }

  if (currentMillis - nextDebounce > debounceDelay) {

    static bool nextPressed = false;

    if (nextState == LOW && !nextPressed) {

      displayPage = (displayPage + 1) % 2;

      nextPressed = true;
    }

    if (nextState == HIGH) {
      nextPressed = false;
    }
  }

  lastNextState = nextState;

  bool selectState = digitalRead(SELECT_BUTTON);

  if (selectState != lastSelectState) {
    selectDebounce = currentMillis;
  }

  if (currentMillis - selectDebounce > debounceDelay) {

    static bool selectPressed = false;

    if (selectState == LOW && !selectPressed) {

      alertLimit = (alertLimit == 20) ? 30 : 20;

      selectPressed = true;
    }

    if (selectState == HIGH) {
      selectPressed = false;
    }
  }

  lastSelectState = selectState;
}

// =====================================
// OLED DISPLAY
// =====================================

void updateOLED() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  if (displayPage == 0) {

    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("SMART PARKING V2");

    display.drawLine(0, 12, 127, 12, SSD1306_WHITE);

    display.setCursor(0, 19);
    display.println("DISTANCE:");

    display.setTextSize(2);
    display.setCursor(0, 31);

    if (distanceCM < 0) {
      display.println("NO ECHO");
    } else {
      display.print(distanceCM, 1);
      display.println(" cm");
    }

    display.setTextSize(1);
    display.setCursor(0, 54);

    if (distanceCM < 0) {
      display.println("CHECK SENSOR");
    } else if (distanceCM <= alertLimit) {
      display.println("WARNING: TOO CLOSE!");
    } else {
      display.println("STATUS: SAFE");
    }

  } else {

    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("SYSTEM INFORMATION");

    display.drawLine(0, 12, 127, 12, SSD1306_WHITE);

    display.setCursor(0, 19);
    display.print("WiFi: ");

    display.println(
      WiFi.status() == WL_CONNECTED
      ? "CONNECTED"
      : "DISCONNECTED"
    );

    display.setCursor(0, 31);
    display.print("Limit: ");
    display.print(alertLimit);
    display.println(" cm");

    display.setCursor(0, 43);
    display.print("IP: ");

    if (WiFi.status() == WL_CONNECTED) {
      display.println(WiFi.localIP());
    } else {
      display.println("Not connected");
    }
  }

  display.display();
}

// =====================================
// WEB DASHBOARD
// =====================================

void handleRoot() {

  String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Smart Parking V2</title>
    <style>
      body {
        background: #101827;
        color: white;
        font-family: Arial;
        text-align: center;
        padding: 25px;
      }
      .card {
        background: #1e293b;
        padding: 25px;
        border-radius: 15px;
        max-width: 350px;
        margin: auto;
      }
      .distance {
        font-size: 42px;
        font-weight: bold;
      }
      a {
        color: #38bdf8;
      }
    </style>
  </head>
  <body>
    <h2>SMART PARKING V2</h2>
    <div class="card">
      <p>LIVE DISTANCE</p>
      <div class="distance" id="distance">-- cm</div>
      <h3 id="status">Loading...</h3>
      <p id="limit">Alert limit: -- cm</p>
      <p id="wifi">WiFi: --</p>
    </div>

    <p>
      <a href="/update">OPEN WEB OTA UPDATER</a>
    </p>

    <script>
      async function updateData() {
        try {
          const response = await fetch('/status');
          const data = await response.json();

          document.getElementById('distance').textContent =
            data.distance < 0 ? 'NO ECHO' : data.distance + ' cm';

          document.getElementById('status').textContent =
            data.status;

          document.getElementById('limit').textContent =
            'Alert limit: ' + data.limit + ' cm';

          document.getElementById('wifi').textContent =
            'WiFi: ' + data.wifi;

        } catch(e) {
          document.getElementById('status').textContent =
            'Connection lost';
        }
      }

      updateData();
      setInterval(updateData, 1000);
    </script>
  </body>
  </html>
  )rawliteral";

  httpServer.send(200, "text/html", html);
}

// =====================================
// WEB STATUS API
// =====================================

void handleStatus() {

  String status;

  if (distanceCM < 0) {
    status = "NO ECHO";
  } else if (distanceCM <= alertLimit) {
    status = "WARNING";
  } else {
    status = "SAFE";
  }

  String json = "{";

  json += "\"distance\":";
  json += String(distanceCM, 1);

  json += ",\"limit\":";
  json += String(alertLimit);

  json += ",\"status\":\"";
  json += status;
  json += "\"";

  json += ",\"wifi\":\"";
  json += (WiFi.status() == WL_CONNECTED
    ? "CONNECTED"
    : "DISCONNECTED");
  json += "\"";

  json += "}";

  httpServer.send(
    200,
    "application/json",
    json
  );
}

// =====================================
// SETUP
// =====================================

void setup() {

  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(NEXT_BUTTON, INPUT_PULLUP);
  pinMode(SELECT_BUTTON, INPUT_PULLUP);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(TRIG_PIN, LOW);

  // OLED
  Wire.begin(D2, D1);

  if (!display.begin(
    SSD1306_SWITCHCAPVCC,
    0x3C
  )) {
    Serial.println("OLED ERROR");
  } else {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("STARTING SYSTEM...");
    display.display();
  }

  // WIFI CONNECTION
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
  MDNS.begin("esp8266");
  mdnsStarted = (WiFi.status() == WL_CONNECTED);

  if (mdnsStarted) {
    MDNS.addService("http", "tcp", 80);
  }

  // WEB OTA
  httpUpdater.setup(&httpServer);

  // WEB DASHBOARD
  httpServer.on("/", handleRoot);
  httpServer.on("/status", handleStatus);

  httpServer.begin();

  Serial.println("HTTP SERVER STARTED");

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP ADDRESS: ");
    Serial.println(WiFi.localIP());

    Serial.println(
      "OTA: http://esp8266.local/update"
    );
  }
}

// =====================================
// MAIN LOOP
// =====================================

void loop() {

  MDNS.update();

  httpServer.handleClient();

  unsigned long currentMillis = millis();

  // Retry mDNS if WiFi connects later
  if (
    WiFi.status() == WL_CONNECTED &&
    !mdnsStarted
  ) {
    if (MDNS.begin("esp8266")) {
      MDNS.addService("http", "tcp", 80);
      mdnsStarted = true;
    }
  }

  // Distance measurement
  if (
    currentMillis - previousMeasure >=
    measureInterval
  ) {
    previousMeasure = currentMillis;
    measureDistance();
  }

  // LED warning
  updateLED(currentMillis);

  // Buttons
  updateButtons(currentMillis);

  // OLED refresh
  if (
    currentMillis - previousDisplay >=
    displayInterval
  ) {
    previousDisplay = currentMillis;
    updateOLED();
  }

  yield();
}
