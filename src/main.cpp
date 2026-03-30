#include "common.h"

// Extern declarations for route handlers
extern void handleRoot();
extern void handleStatus();
extern void handleSequence();
extern void handleStop();
extern void handleOptions();
extern void handleNotFound();
extern void handleDocs();
extern void handleOpenApiYaml();

// Extern declarations for common logic defined in common.cpp
extern void updateScheduledActions();

void configureRoutes() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/sequence", HTTP_POST, handleSequence);
  server.on("/stop", HTTP_POST, handleStop);
  server.on("/docs", HTTP_GET, handleDocs);
  server.on("/openapi.yaml", HTTP_GET, handleOpenApiYaml);
  server.on("/", HTTP_OPTIONS, handleOptions);
  server.on("/status", HTTP_OPTIONS, handleOptions);
  server.on("/sequence", HTTP_OPTIONS, handleOptions);
  server.on("/stop", HTTP_OPTIONS, handleOptions);
  server.onNotFound(handleNotFound);
}

void connectToWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(device_name);

  wifi_manager.setConfigPortalBlocking(false);
  wifi_manager.setConfigPortalTimeout(wifi_manager_portal_timeout_s);
  wifi_manager.setConnectTimeout(10);

  Serial.println("Starting WiFiManager (Non-blocking)");
  Serial.print("Setup AP: ");
  Serial.println(wifi_manager_ap_name);

  // returns immediately in non-blocking mode
  wifi_manager.autoConnect(wifi_manager_ap_name, wifi_manager_ap_password);
}

void configurePumpPins() {
  for (size_t pump_index = 0; pump_index < max_pumps; ++pump_index) {
    if (!isValidPumpIndex(pump_index)) continue;
    pinMode(pump_pins[pump_index], OUTPUT);
    writePumpPin(pump_index, false);
  }
}

void setup() {
  delay(5000);
  Serial.begin(115200);

  unsigned long wait_start = millis();
  while (!Serial && millis() - wait_start < serial_wait_timeout_ms) {
    delay(10);
  }

  configurePumpPins();
  clearSequence();

  Serial.println("--- CodeBar Core: Hardware Initialized ---");

  WiFi.setAutoReconnect(true);
  connectToWifi();
  configureRoutes();
  server.begin();

  if (MDNS.begin(device_name)) {
    Serial.println("mDNS responder started");
  }

  Serial.println("HTTP server started (Service may be limited until Wi-Fi connects)");
}

void loop() {
  wifi_manager.process(); // called for non-blocking WiFiManager
  updateScheduledActions();
  server.handleClient();
  
  unsigned long now = millis();

  if (now - last_heartbeat_ms >= heartbeat_interval_ms) {
    last_heartbeat_ms = now;
    Serial.print("Heartbeat | Uptime: ");
    Serial.print(now / 1000);
    Serial.print("s | WiFi Status: ");
    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("Connected (");
      Serial.print(WiFi.localIP());
      Serial.println(")");
    } else {
      Serial.println("Disconnected");
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (now - last_wifi_reconnect_attempt_ms >= wifi_reconnect_interval_ms) {
      last_wifi_reconnect_attempt_ms = now;
      Serial.println("WiFi disconnected. Attempting manual reconnect...");
      WiFi.begin(); // will try the last saved credentials
    }
  }

  delay(2);
}
