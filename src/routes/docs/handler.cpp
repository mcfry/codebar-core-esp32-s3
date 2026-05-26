#include "common.h"


void handleDocs() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <meta name="description" content="CodeBar Core API Documentation" />
  <title>CodeBar Core API Docs</title>
  <link rel="stylesheet" href="https://unpkg.com/swagger-ui-dist@5.11.0/swagger-ui.css" />
  <style>
    html { box-sizing: border-box; overflow: -moz-scrollbars-vertical; overflow-y: scroll; }
    *, *:before, *:after { box-sizing: inherit; }
    body { margin: 0; background: #fafafa; }
  </style>
</head>
<body>
  <div id="swagger-ui"></div>
  <script src="https://unpkg.com/swagger-ui-dist@5.11.0/swagger-ui-bundle.js" crossorigin></script>
  <script src="https://unpkg.com/swagger-ui-dist@5.11.0/swagger-ui-standalone-preset.js" crossorigin></script>
  <script>
    window.onload = () => {
      window.ui = SwaggerUIBundle({
        url: '/openapi.json',
        dom_id: '#swagger-ui',
        deepLinking: true,
        presets: [
          SwaggerUIBundle.presets.apis,
          SwaggerUIStandalonePreset
        ],
        layout: "BaseLayout",
      });
    };
  </script>
</body>
</html>
)rawliteral";

  sendResponse(200, "text/html", html);
}

static String g_openapi_json_cache;

String buildOpenApiJson() {
  JsonDocument doc;

  doc["openapi"] = "3.0.0";
  doc["info"]["title"] = "CodeBar Core API";
  doc["info"]["description"] = "API for controlling a multi-pump automated bar system.";
  doc["info"]["version"] = "1.0.0";

  JsonArray servers = doc["servers"].to<JsonArray>();
  JsonObject s1 = servers.add<JsonObject>();
  s1["url"] = "/";
  s1["description"] = "This Server";
  JsonObject s2 = servers.add<JsonObject>();
  s2["url"] = "http://codebar-core.local";
  s2["description"] = "Local mDNS address";
  JsonObject s3 = servers.add<JsonObject>();
  s3["url"] = "http://{ip_address}";
  s3["description"] = "Direct IP address";
  JsonObject s3vars = s3["variables"].to<JsonObject>();
  JsonObject ipVar = s3vars["ip_address"].to<JsonObject>();
  ipVar["default"] = "10.0.0.38";

  JsonObject paths = doc["paths"].to<JsonObject>();

  JsonObject rootPath = paths["/"].to<JsonObject>();
  JsonObject rootGet = rootPath["get"].to<JsonObject>();
  rootGet["summary"] = "Root Information";
  rootGet["description"] = "Returns device identification, available routes, and current status.";
  JsonObject rootGet200 = rootGet["responses"]["200"].to<JsonObject>();
  rootGet200["description"] = "OK";
  JsonObject rootGetContent = rootGet200["content"]["application/json"].to<JsonObject>();
  rootGetContent["schema"]["$ref"] = "#/components/schemas/RootResponse";
  JsonObject rootOptions = rootPath["options"].to<JsonObject>();
  rootOptions["summary"] = "CORS preflight";
  JsonObject rootOpt200 = rootOptions["responses"]["200"].to<JsonObject>();
  rootOpt200["description"] = "OK";

  JsonObject statusPath = paths["/status"].to<JsonObject>();
  JsonObject statusGet = statusPath["get"].to<JsonObject>();
  statusGet["summary"] = "Device Status";
  statusGet["description"] = "Returns real-time status of the Wi-Fi, uptime, and all pump states.";
  JsonObject statusGet200 = statusGet["responses"]["200"].to<JsonObject>();
  statusGet200["description"] = "OK";
  JsonObject statusGetContent = statusGet200["content"]["application/json"].to<JsonObject>();
  statusGetContent["schema"]["$ref"] = "#/components/schemas/StatusResponse";
  JsonObject statusOptions = statusPath["options"].to<JsonObject>();
  statusOptions["summary"] = "CORS preflight";
  JsonObject statusOpt200 = statusOptions["responses"]["200"].to<JsonObject>();
  statusOpt200["description"] = "OK";

  JsonObject wifiPath = paths["/wifi"].to<JsonObject>();
  JsonObject wifiGet = wifiPath["get"].to<JsonObject>();
  wifiGet["summary"] = "Open WiFi Management";
  wifiGet["description"] = "Starts the WiFiManager management UI on a separate port and redirects the browser there.";
  JsonObject wifi302 = wifiGet["responses"]["302"].to<JsonObject>();
  wifi302["description"] = "Redirect to the WiFi management UI";
  JsonObject wifi503 = wifiGet["responses"]["503"].to<JsonObject>();
  wifi503["description"] = "Device is not currently connected to WiFi";
  JsonObject wifiOptions = wifiPath["options"].to<JsonObject>();
  wifiOptions["summary"] = "CORS preflight";
  JsonObject wifiOpt200 = wifiOptions["responses"]["200"].to<JsonObject>();
  wifiOpt200["description"] = "OK";

  JsonObject seqPath = paths["/sequence"].to<JsonObject>();
  JsonObject seqPost = seqPath["post"].to<JsonObject>();
  seqPost["summary"] = "Execute Sequence";
  seqPost["description"] = "Schedules a series of pump actions to run in sequence or parallel.";
  JsonObject seqReqBody = seqPost["requestBody"].to<JsonObject>();
  seqReqBody["required"] = true;
  JsonObject seqSchema = seqPost["requestBody"]["content"]["application/json"]["schema"].to<JsonObject>();
  seqSchema["type"] = "object";
  JsonArray seqRequired = seqSchema["required"].to<JsonArray>();
  seqRequired.add("sequence");
  JsonObject seqProps = seqSchema["properties"].to<JsonObject>();
  JsonObject seqProp = seqProps["sequence"].to<JsonObject>();
  seqProp["type"] = "array";
  seqProp["items"]["$ref"] = "#/components/schemas/PumpAction";
  JsonObject seq200 = seqPost["responses"]["200"].to<JsonObject>();
  seq200["description"] = "Sequence Accepted";
  JsonObject seq200Schema = seq200["content"]["application/json"]["schema"].to<JsonObject>();
  seq200Schema["type"] = "object";
  JsonObject seq200Props = seq200Schema["properties"].to<JsonObject>();
  seq200Props["accepted"]["type"] = "boolean";
  seq200Props["scheduled_action_count"]["type"] = "integer";
  seq200Props["status"]["$ref"] = "#/components/schemas/StatusResponse";
  JsonObject seq400 = seqPost["responses"]["400"].to<JsonObject>();
  seq400["description"] = "Invalid Request";
  JsonObject seqOptions = seqPath["options"].to<JsonObject>();
  seqOptions["summary"] = "CORS preflight";
  JsonObject seqOpt200 = seqOptions["responses"]["200"].to<JsonObject>();
  seqOpt200["description"] = "OK";

  JsonObject stopPath = paths["/stop"].to<JsonObject>();
  JsonObject stopPost = stopPath["post"].to<JsonObject>();
  stopPost["summary"] = "Emergency Stop";
  stopPost["description"] = "Immediately stops all active sequences and turns off all pumps.";
  JsonObject stop200 = stopPost["responses"]["200"].to<JsonObject>();
  stop200["description"] = "Stopped";
  JsonObject stop200Content = stop200["content"]["application/json"].to<JsonObject>();
  stop200Content["schema"]["$ref"] = "#/components/schemas/StatusResponse";
  JsonObject stopOptions = stopPath["options"].to<JsonObject>();
  stopOptions["summary"] = "CORS preflight";
  JsonObject stopOpt200 = stopOptions["responses"]["200"].to<JsonObject>();
  stopOpt200["description"] = "OK";

  JsonObject schemas = doc["components"]["schemas"].to<JsonObject>();

  JsonObject pumpAction = schemas["PumpAction"].to<JsonObject>();
  pumpAction["type"] = "object";
  JsonArray pumpActionRequired = pumpAction["required"].to<JsonArray>();
  pumpActionRequired.add("pump");
  pumpActionRequired.add("duration_ms");
  JsonObject pumpActionProps = pumpAction["properties"].to<JsonObject>();
  JsonObject pumpActionPump = pumpActionProps["pump"].to<JsonObject>();
  pumpActionPump["type"] = "integer";
  pumpActionPump["description"] = "1-based index of the pump.";
  pumpActionPump["minimum"] = 1;
  size_t configured_pump_count = 0;
  for (size_t i = 0; i < max_pumps; i++) {
    if (pump_pins[i] >= 0) configured_pump_count++;
  }
  pumpActionPump["maximum"] = configured_pump_count;
  JsonObject pumpActionStart = pumpActionProps["start_ms"].to<JsonObject>();
  pumpActionStart["type"] = "integer";
  pumpActionStart["description"] = "Delay in milliseconds before starting this action.";
  pumpActionStart["default"] = 0;
  JsonObject pumpActionDur = pumpActionProps["duration_ms"].to<JsonObject>();
  pumpActionDur["type"] = "integer";
  pumpActionDur["description"] = "How long to run the pump in milliseconds.";
  pumpActionDur["minimum"] = 1;
  pumpActionDur["maximum"] = max_action_duration_ms;

  JsonObject rootResponse = schemas["RootResponse"].to<JsonObject>();
  rootResponse["type"] = "object";
  JsonObject rootResponseProps = rootResponse["properties"].to<JsonObject>();
  rootResponseProps["name"]["type"] = "string";
  JsonObject rootRoutes = rootResponseProps["routes"].to<JsonObject>();
  rootRoutes["type"] = "array";
  rootRoutes["items"]["type"] = "string";
  rootResponseProps["request_shape"]["type"] = "object";
  rootResponseProps["status"]["$ref"] = "#/components/schemas/StatusResponse";

  JsonObject statusResponse = schemas["StatusResponse"].to<JsonObject>();
  statusResponse["type"] = "object";
  JsonObject statusResponseProps = statusResponse["properties"].to<JsonObject>();
  statusResponseProps["device"]["type"] = "string";
  statusResponseProps["wifi_connected"]["type"] = "boolean";
  statusResponseProps["wifi_mode"]["type"] = "string";
  JsonObject statusIp = statusResponseProps["ip"].to<JsonObject>();
  statusIp["type"] = "string";
  statusIp["nullable"] = true;
  statusResponseProps["configured_pumps_count"]["type"] = "integer";
  JsonObject statusMaxDur = statusResponseProps["max_action_duration_ms"].to<JsonObject>();
  statusMaxDur["type"] = "integer";
  statusMaxDur["description"] = "The maximum allowed duration for a single pump action in milliseconds.";
  statusResponseProps["sequence_active"]["type"] = "boolean";
  statusResponseProps["sequence_started_at_ms"]["type"] = "integer";
  statusResponseProps["scheduled_action_count"]["type"] = "integer";
  statusResponseProps["uptime_ms"]["type"] = "integer";
  JsonObject statusPumps = statusResponseProps["pumps"].to<JsonObject>();
  statusPumps["type"] = "array";
  statusPumps["items"]["$ref"] = "#/components/schemas/PumpStatus";

  JsonObject pumpStatus = schemas["PumpStatus"].to<JsonObject>();
  pumpStatus["type"] = "object";
  JsonObject pumpStatusProps = pumpStatus["properties"].to<JsonObject>();
  pumpStatusProps["pump"]["type"] = "integer";
  pumpStatusProps["configured"]["type"] = "boolean";
  pumpStatusProps["pin"]["type"] = "integer";
  pumpStatusProps["on"]["type"] = "boolean";
  JsonObject pumpStatusHealth = pumpStatusProps["pin_health"].to<JsonObject>();
  pumpStatusHealth["type"] = "string";
  JsonArray pumpStatusHealthEnum = pumpStatusHealth["enum"].to<JsonArray>();
  pumpStatusHealthEnum.add("ok");
  pumpStatusHealthEnum.add("mismatch");
  pumpStatusHealthEnum.add("unconfigured");
  pumpStatusProps["scheduled"]["type"] = "boolean";
  pumpStatusProps["active_actions"]["type"] = "integer";

  String output;
  serializeJson(doc, output);
  return output;
}

void handleOpenApiJson() {
  if (g_openapi_json_cache.length() == 0) {
    g_openapi_json_cache = buildOpenApiJson();
  }
  sendJson(200, g_openapi_json_cache);
}
