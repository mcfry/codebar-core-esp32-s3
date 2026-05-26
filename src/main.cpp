#include "common.h"

extern void handleRoot();
extern void handleStatus();
extern void handleSequence();
extern void handleStop();
extern void handleOptions();
extern void handleNotFound();
extern void handleDocs();
extern void handleOpenApiJson();

extern void updateScheduledActions();

const uint16_t wifi_management_port = 8081;
const unsigned long wifi_reconnect_grace_period_ms = 60000;

bool wifi_saved_credentials_detected = false;
bool wifi_was_connected = false;
bool wifi_disconnect_in_progress = false;
unsigned long wifi_disconnect_started_at_ms = 0;

void handlePortalNoContent() {
  if (!wifi_manager.server) {
    return;
  }

  wifi_manager.server->send(204, "text/plain", "");
}

void configurePortalNoiseHandlers() {
  if (!wifi_manager.server) {
    return;
  }

  wifi_manager.server->on("/favicon.ico", handlePortalNoContent);
  wifi_manager.server->on("/apple-touch-icon.png", handlePortalNoContent);
  wifi_manager.server->on("/apple-touch-icon-precomposed.png", handlePortalNoContent);
  wifi_manager.server->on("/robots.txt", handlePortalNoContent);
}

String buildWiFiManagementUrl() {
  String host = mdns_started ? String(device_name) + ".local" : WiFi.localIP().toString();
  return "http://" + host + ":" + String(wifi_management_port) + "/";
}

void stopHttpApiServer() {
  if (!http_server_started) {
    return;
  }

  server.stop();
  http_server_started = false;
  Serial.println("HTTP API server stopped while WiFi setup portal is active");
}

void stopMdnsService() {
  if (!mdns_started) {
    return;
  }

  MDNS.end();
  mdns_started = false;
  Serial.println("mDNS responder stopped");
}

void startSetupPortal() {
  if (wifi_manager.getConfigPortalActive()) {
    return;
  }

  if (wifi_manager.getWebPortalActive()) {
    wifi_manager.stopWebPortal();
  }

  stopMdnsService();
  stopHttpApiServer();

  wifi_manager.setHttpPort(80);
  wifi_manager.startConfigPortal(wifi_manager_ap_name, wifi_manager_ap_password);
  Serial.println("WiFiManager portal is active");
}

// /wifi endpoint to provide access to the WiFi config portal on port 8081
void handleWiFiManagement() {
  if (WiFi.status() != WL_CONNECTED) {
    sendJson(503, "{\"error\":\"WiFi management is only available while the device is connected to WiFi\"}");
    return;
  }

  if (!wifi_manager.getWebPortalActive()) {
    wifi_manager.setHttpPort(wifi_management_port);
    wifi_manager.startWebPortal();

    Serial.print("WiFi management portal started at ");
    Serial.println(buildWiFiManagementUrl());
  }

  server.sendHeader("Location", buildWiFiManagementUrl());
  sendResponse(302, "text/plain", "Redirecting to WiFi management portal");
}

void configureRoutes(WebServer& http_server, bool include_root, bool include_not_found) {
  if (include_root) {
    http_server.on("/", HTTP_GET, handleRoot);
    http_server.on("/", HTTP_OPTIONS, handleOptions);
  }

  http_server.on("/wifi", HTTP_GET, handleWiFiManagement);
  http_server.on("/status", HTTP_GET, handleStatus);
  http_server.on("/sequence", HTTP_POST, handleSequence);
  http_server.on("/stop", HTTP_POST, handleStop);
  http_server.on("/docs", HTTP_GET, handleDocs);
  http_server.on("/openapi.json", HTTP_GET, handleOpenApiJson);
  http_server.on("/wifi", HTTP_OPTIONS, handleOptions);
  http_server.on("/status", HTTP_OPTIONS, handleOptions);
  http_server.on("/sequence", HTTP_OPTIONS, handleOptions);
  http_server.on("/stop", HTTP_OPTIONS, handleOptions);

  if (include_not_found) {
    http_server.onNotFound(handleNotFound);
  }
}

void handleConfigPortalStart(WiFiManager* manager) {
  Serial.println("WiFi setup portal started");
  Serial.print("Connect to SSID: ");
  Serial.println(manager->getConfigPortalSSID());
  Serial.print("Portal URL: http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("The .local hostname becomes available after the device joins your WiFi.");
}

// Tries connecting to saved WiFi credentials if present o.w portal
void connectToWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(device_name);
  wifi_manager.setHostname(device_name);
  wifi_manager.setAPCallback(handleConfigPortalStart);
  wifi_manager.setWebServerCallback(configurePortalNoiseHandlers);

  wifi_manager.setConfigPortalBlocking(false);
  wifi_manager.setConfigPortalTimeout(wifi_manager_portal_timeout_s);
  wifi_manager.setConnectTimeout(20);
  wifi_manager.setConnectRetries(3);

  wifi_saved_credentials_detected = wifi_manager.getWiFiIsSaved();

  if (wifi_saved_credentials_detected) {
    Serial.print("Saved WiFi found: ");
    Serial.println(wifi_manager.getWiFiSSID());
    Serial.println("Attempting connection using saved WiFi credentials");
    WiFi.begin();
  } else {
    Serial.println("No saved WiFi credentials found. Starting setup portal.");
    Serial.print("Setup AP: ");
    Serial.println(wifi_manager_ap_name);
    startSetupPortal();
  }
}

void configurePumpPins() {
  for (size_t pump_index = 0; pump_index < max_pumps; ++pump_index) {
    if (!isValidPumpIndex(pump_index)) continue;
    digitalWrite(pump_pins[pump_index], PUMP_OFF);
    pinMode(pump_pins[pump_index], OUTPUT);
    writePumpPin(pump_index, false);
  }
}

void beginWifiDisconnectWindow(unsigned long now) {
  if (wifi_disconnect_in_progress) {
    return;
  }

  wifi_disconnect_in_progress = true;
  wifi_disconnect_started_at_ms = now;
}

void clearWifiDisconnectWindow() {
  wifi_disconnect_in_progress = false;
  wifi_disconnect_started_at_ms = 0;
}

bool hasWifiReconnectGracePeriodExpired(unsigned long now) {
  return wifi_disconnect_in_progress &&
    (now - wifi_disconnect_started_at_ms >= wifi_reconnect_grace_period_ms);
}

// --- Main Application Setup ---

void setup() {
  delay(5000); // grace
  Serial.begin(115200);

  unsigned long wait_start = millis();
  while (!Serial && millis() - wait_start < serial_wait_timeout_ms) {
    delay(10);
  }

  configurePumpPins();
  clearSequence();

  Serial.println("--- CodeBar Core: Hardware Initialized ---");

  WiFi.setAutoReconnect(true);
  configureRoutes(server, true, true);
  
  connectToWifi();
  ensureNetworkServices();

  Serial.println("HTTP API will start after WiFi connects");
}

void loop() {
  wifi_manager.process(); // called for non-blocking WiFiManager

  ensureNetworkServices();
  updateScheduledActions();

  if (http_server_started) {
    server.handleClient();
  }
  
  unsigned long now = millis();
  bool wifi_connected = (WiFi.status() == WL_CONNECTED);

  // when WiFi drops unexpectedly
  if (!wifi_connected && wifi_was_connected) {
    stopMdnsService();
    if (wifi_manager.getWebPortalActive()) {
      wifi_manager.stopWebPortal();
      Serial.println("WiFi management portal stopped after WiFi disconnect");
    }
  }

  if (wifi_connected) {
    wifi_saved_credentials_detected = true;
    clearWifiDisconnectWindow();
  } else {
    beginWifiDisconnectWindow(now);
  }

  wifi_was_connected = wifi_connected;

  if (now - last_heartbeat_ms >= heartbeat_interval_ms) {
    last_heartbeat_ms = now;
    Serial.print("Heartbeat | Uptime: ");
    Serial.print(now / 1000);
    Serial.print("s | WiFi Status: ");
    if (wifi_connected) {
      Serial.print("Connected (");
      Serial.print(WiFi.localIP());
      Serial.println(")");
    } else {
      Serial.println("Disconnected");
    }
  }

  if (!wifi_connected) {
    if (now - last_wifi_reconnect_attempt_ms >= wifi_reconnect_interval_ms) {
      last_wifi_reconnect_attempt_ms = now;

      if (!isPortalServerActive()) {
        bool should_start_setup_portal = !wifi_saved_credentials_detected ||
          hasWifiReconnectGracePeriodExpired(now);

        if (should_start_setup_portal) {
          Serial.println("Saved WiFi did not reconnect in time. Starting setup portal.");
          Serial.print("Setup AP: ");
          Serial.println(wifi_manager_ap_name);
          startSetupPortal();
        } else {
          Serial.println("WiFi disconnected. Attempting manual reconnect...");
          WiFi.begin(); // will try the last saved credentials
        }
      }
    }
  }

  delay(2);
}
