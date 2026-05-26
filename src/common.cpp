#include "common.h"

// --- Constants ---
const unsigned long serial_wait_timeout_ms = 3000;
const unsigned long max_action_duration_ms = 500000;
const unsigned long wifi_manager_portal_timeout_s = 0;
const unsigned long wifi_reconnect_interval_ms = 15000;
const unsigned long heartbeat_interval_ms = 60000;
const size_t max_pumps = 8;
const size_t max_actions = 16;

const char* device_name = "codebar-core";
const char* wifi_manager_ap_name = "codebar-core-setup";
const char* wifi_manager_ap_password = "codebar123";

const int PUMP_ON = LOW;
const int PUMP_OFF = HIGH;

// NOTE: may be able to send OTA update to set these via webapp to avoid hardset
const int pump_pins[max_pumps] = {4, 5, 6, 7, 15, 16, 17, -1};

// --- Global State ---
WebServer server(80);
WiFiManager wifi_manager;

PumpAction scheduled_actions[max_actions];
size_t scheduled_action_count = 0;
unsigned long sequence_started_at_ms = 0;
bool sequence_active = false;
int active_action_counts[max_pumps] = {0};
bool pump_states[max_pumps] = {false};
bool http_server_started = false;
bool mdns_started = false;
unsigned long last_wifi_reconnect_attempt_ms = 0;
unsigned long last_heartbeat_ms = 0;

// Shared Helper Functions

// Checks whether WiFiManager is running any embedded setup portal
bool isPortalServerActive() {
  return wifi_manager.server != nullptr &&
    (wifi_manager.getConfigPortalActive() || wifi_manager.getWebPortalActive());
}

void sendResponse(int status_code, const char* content_type, const String& body) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(status_code, content_type, body);
}

void sendResponse(int status_code, const char* content_type, const char* body) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.send(status_code, content_type, body);
}

void sendJson(int status_code, const String& body) {
  sendResponse(status_code, "application/json", body);
}

// Verifies both HTTP Server and mDNS responder are running while connected
void ensureNetworkServices() {
  if (WiFi.status() != WL_CONNECTED || isPortalServerActive()) {
    return;
  }

  if (!http_server_started) {
    server.begin();
    http_server_started = true;
    Serial.println("HTTP API server started");
  }

  if (!mdns_started) {
    if (MDNS.begin(device_name)) {
      MDNS.addService("http", "tcp", 80);
      mdns_started = true;
      Serial.print("mDNS responder started at http://");
      Serial.print(device_name);
      Serial.println(".local");
    } else {
      Serial.println("mDNS startup failed, will retry on the next loop");
    }
  }
}

void appendPumpState(JsonArray pumps_array, size_t pump_index) {
  JsonObject pump = pumps_array.add<JsonObject>();
  bool is_configured = pump_pins[pump_index] >= 0;

  pump["pump"] = pump_index + 1;
  pump["configured"] = is_configured;
  pump["pin"] = is_configured ? pump_pins[pump_index] : -1;
  pump["on"] = pump_states[pump_index];

  if (is_configured) {
    int physical_level = digitalRead(pump_pins[pump_index]);
    int expected_level = pump_states[pump_index] ? PUMP_ON : PUMP_OFF;
    pump["pin_health"] = (physical_level == expected_level) ? "ok" : "mismatch";
  } else {
    pump["pin_health"] = "unconfigured";
  }

  bool is_scheduled = false;
  if (sequence_active) {
    for (size_t i = 0; i < scheduled_action_count; i++) {
      if (scheduled_actions[i].pump_index == pump_index && !scheduled_actions[i].completed) {
        is_scheduled = true;
        break;
      }
    }
  }
  pump["scheduled"] = is_scheduled;
  pump["active_actions"] = active_action_counts[pump_index];
}

// Aggregates WiFi status, system constraints, and the states
// of all individual hardware pumps
void populateStatusDocument(JsonDocument& doc) {
  size_t configured_count = 0;
  for (size_t i = 0; i < max_pumps; i++) {
    if (pump_pins[i] >= 0) configured_count++;
  }

  doc["device"] = device_name;
  doc["wifi_connected"] = (WiFi.status() == WL_CONNECTED);
  doc["wifi_mode"] = WiFi.status() == WL_CONNECTED ? "station" : "disconnected";
  if (WiFi.status() == WL_CONNECTED) {
    doc["ip"] = WiFi.localIP().toString();
  } else {
    doc["ip"] = nullptr;
  }
  doc["configured_pumps_count"] = configured_count;
  doc["max_action_duration_ms"] = max_action_duration_ms;
  doc["sequence_active"] = sequence_active;
  doc["sequence_started_at_ms"] = sequence_started_at_ms;
  doc["scheduled_action_count"] = scheduled_action_count;
  doc["uptime_ms"] = millis();

  JsonArray pumps = doc["pumps"].to<JsonArray>();
  for (size_t pump_index = 0; pump_index < max_pumps; ++pump_index) {
    appendPumpState(pumps, pump_index);
  }
}

String buildStatusJson() {
  JsonDocument doc;
  populateStatusDocument(doc);
  String output;
  serializeJson(doc, output);
  return output;
}

bool isValidPumpIndex(size_t pump_index) {
  return pump_index < max_pumps && pump_pins[pump_index] >= 0;
}

void writePumpPin(size_t pump_index, bool turn_on) {
  if (!isValidPumpIndex(pump_index)) return;
  
  bool previous_state = pump_states[pump_index];
  if (previous_state == turn_on) {
    return;
  }

  pump_states[pump_index] = turn_on;
  digitalWrite(pump_pins[pump_index], turn_on ? PUMP_ON : PUMP_OFF);

  Serial.print("Pump ");
  Serial.print(pump_index + 1);
  Serial.println(turn_on ? " state: ON" : " state: OFF");
}

void stopAllPumps() {
  for (size_t pump_index = 0; pump_index < max_pumps; ++pump_index) {
    active_action_counts[pump_index] = 0;
    if (isValidPumpIndex(pump_index)) {
      writePumpPin(pump_index, false);
    }
  }
}

void clearSequence() {
  sequence_active = false;
  sequence_started_at_ms = 0;
  scheduled_action_count = 0;
  stopAllPumps();
}

void startAction(PumpAction& action) {
  action.started = true;
  active_action_counts[action.pump_index] += 1;
  writePumpPin(action.pump_index, true);

  Serial.print("Started action for pump ");
  Serial.print(action.pump_index + 1);
  Serial.print(" at ");
  Serial.print(action.start_offset_ms);
  Serial.print(" ms for ");
  Serial.print(action.duration_ms);
  Serial.println(" ms");
}

void finishAction(PumpAction& action) {
  action.completed = true;
  if (active_action_counts[action.pump_index] > 0) {
    active_action_counts[action.pump_index] -= 1;
  }

  if (active_action_counts[action.pump_index] == 0) {
    writePumpPin(action.pump_index, false);
  }

  Serial.print("Completed action for pump ");
  Serial.println(action.pump_index + 1);
}

void updateScheduledActions() {
  if (!sequence_active) return;

  unsigned long elapsed_ms = millis() - sequence_started_at_ms;
  bool any_pending = false;

  for (size_t action_index = 0; action_index < scheduled_action_count; ++action_index) {
    PumpAction& action = scheduled_actions[action_index];

    if (!action.started && elapsed_ms >= action.start_offset_ms) {
      startAction(action);
    }

    if (action.started && !action.completed && elapsed_ms >= action.start_offset_ms + action.duration_ms) {
      finishAction(action);
    }

    if (!action.completed) {
      any_pending = true;
    }
  }

  if (!any_pending) {
    Serial.println("Sequence complete");
    sequence_active = false;
    scheduled_action_count = 0;
  }
}
