#include "common.h"

void handleOptions() {
  sendJson(200, "{}");
}

void handleNotFound() {
  sendJson(404, "{\"error\":\"Not found\"}");
}
