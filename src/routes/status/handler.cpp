#include "common.h"

void handleStatus() {
  sendJson(200, buildStatusJson());
}
