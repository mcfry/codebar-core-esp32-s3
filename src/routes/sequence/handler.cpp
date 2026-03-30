#include "common.h"

void handleSequence() {
  String body = server.arg("plain");
  if (body.length() == 0) {
    sendJson(400, "{\"error\":\"Expected JSON request body\"}");
    return;
  }

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, body);
  if (error) {
    JsonDocument response;
    response["error"] = "Invalid JSON body";
    response["details"] = error.c_str();
    String output;
    serializeJson(response, output);
    sendJson(400, output);
    return;
  }

  JsonArray sequence = doc["sequence"].as<JsonArray>();
  if (sequence.isNull()) {
    sendJson(400, "{\"error\":\"Expected a sequence array\"}");
    return;
  }

  size_t action_count = sequence.size();
  if (action_count == 0 || action_count > max_actions) {
    sendJson(400, "{\"error\":\"sequence must contain between 1 and 16 actions\"}");
    return;
  }

  PumpAction next_actions[max_actions];
  size_t next_count = 0;

  for (JsonVariant value : sequence) {
    JsonObject action = value.as<JsonObject>();
    if (action.isNull()) {
      sendJson(400, "{\"error\":\"Each sequence item must be an object\"}");
      return;
    }

    if (!action["pump"].is<uint8_t>() || !action["duration_ms"].is<unsigned long>()) {
      sendJson(400, "{\"error\":\"Each action requires numeric pump and duration_ms fields\"}");
      return;
    }

    uint8_t requested_pump = action["pump"].as<uint8_t>();
    if (requested_pump == 0) {
      sendJson(400, "{\"error\":\"pump numbering starts at 1\"}");
      return;
    }

    size_t pump_index = requested_pump - 1;
    if (!isValidPumpIndex(pump_index)) {
      sendJson(400, "{\"error\":\"Requested pump is not configured on this device\"}");
      return;
    }

    unsigned long duration_ms = action["duration_ms"].as<unsigned long>();
    unsigned long start_offset_ms = action["start_ms"].is<unsigned long>()
      ? action["start_ms"].as<unsigned long>()
      : 0;

    if (duration_ms == 0 || duration_ms > max_action_duration_ms) {
      String error_msg = "{\"error\":\"duration_ms must be between 1 and ";
      error_msg += String(max_action_duration_ms);
      error_msg += "\"}";
      sendJson(400, error_msg);
      return;
    }

    next_actions[next_count].pump_index = static_cast<uint8_t>(pump_index);
    next_actions[next_count].start_offset_ms = start_offset_ms;
    next_actions[next_count].duration_ms = duration_ms;
    next_actions[next_count].started = false;
    next_actions[next_count].completed = false;
    next_count += 1;
  }

  clearSequence();
  for (size_t action_index = 0; action_index < next_count; ++action_index) {
    scheduled_actions[action_index] = next_actions[action_index];
  }

  scheduled_action_count = next_count;
  sequence_started_at_ms = millis();
  sequence_active = true;

  JsonDocument response;
  response["accepted"] = true;
  response["scheduled_action_count"] = scheduled_action_count;
  JsonObject status = response["status"].to<JsonObject>();
  JsonDocument status_doc;
  populateStatusDocument(status_doc);
  status.set(status_doc.as<JsonObject>());

  String output;
  serializeJson(response, output);
  sendJson(200, output);
}
