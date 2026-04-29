#include "common.h"

void handleRoot() {
  JsonDocument doc;
  doc["name"] = device_name;

  JsonArray routes = doc["routes"].to<JsonArray>();
  routes.add("GET /wifi");
  routes.add("GET /status");
  routes.add("POST /sequence");
  routes.add("POST /stop");

  JsonObject request_shape = doc["request_shape"].to<JsonObject>();
  request_shape["sequence"] = "Array of { pump, start_ms, duration_ms }";
  request_shape["pump"] = "1-based pump number";
  request_shape["start_ms"] = "optional, defaults to 0";
  request_shape["duration_ms"] = "required, 1 to 500000";

  JsonObject status = doc["status"].to<JsonObject>();
  JsonDocument status_doc;
  populateStatusDocument(status_doc);
  status.set(status_doc.as<JsonObject>());

  String output;
  serializeJson(doc, output);
  sendJson(200, output);
}
