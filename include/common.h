#ifndef COMMON_H
#define COMMON_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>

// --- Constants ---
extern const unsigned long serial_wait_timeout_ms;
extern const unsigned long max_action_duration_ms;
extern const unsigned long wifi_manager_portal_timeout_s;
extern const unsigned long wifi_reconnect_interval_ms;
extern const unsigned long heartbeat_interval_ms;
extern const size_t max_pumps;
extern const size_t max_actions;

extern const char* device_name;
extern const char* wifi_manager_ap_name;
extern const char* wifi_manager_ap_password;

extern const int PUMP_ON;
extern const int PUMP_OFF;
extern const int pump_pins[];

// --- Structs ---
struct PumpAction {
  uint8_t pump_index;
  unsigned long start_offset_ms;
  unsigned long duration_ms;
  bool started;
  bool completed;
};

// --- Global State ---
extern WebServer server;
extern WiFiManager wifi_manager;
extern PumpAction scheduled_actions[];
extern size_t scheduled_action_count;
extern unsigned long sequence_started_at_ms;
extern bool sequence_active;
extern int active_action_counts[];
extern bool pump_states[];
extern bool http_server_started;
extern bool mdns_started;
extern unsigned long last_wifi_reconnect_attempt_ms;
extern unsigned long last_heartbeat_ms;

// --- Helper Functions ---
bool isPortalServerActive();
void sendResponse(int status_code, const char* content_type, const String& body);
void sendResponse(int status_code, const char* content_type, const char* body);
void sendJson(int status_code, const String& body);
void ensureNetworkServices();
void populateStatusDocument(JsonDocument& doc);
String buildStatusJson();
bool isValidPumpIndex(size_t pump_index);
void writePumpPin(size_t pump_index, bool turn_on);
void stopAllPumps();
void clearSequence();

#endif
