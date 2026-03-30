#include "common.h"

void handleStop() {
  clearSequence();
  sendJson(200, buildStatusJson());
}
