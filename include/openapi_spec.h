#ifndef OPENAPI_SPEC_H
#define OPENAPI_SPEC_H

const char* OPENAPI_SPEC_YAML = R"rawliteral(
openapi: 3.0.0
info:
  title: CodeBar Core API
  description: API for controlling a multi-pump automated bar system.
  version: 1.0.0
servers:
  - url: /
    description: This Server
  - url: http://codebar-core.local
    description: Local mDNS address
  - url: http://{ip_address}
    description: Direct IP address
    variables:
      ip_address:
        default: 10.0.0.38

paths:
  /:
    get:
      summary: Root Information
      description: Returns device identification, available routes, and current status.
      responses:
        '200':
          description: OK
          content:
            application/json:
              schema:
                $ref: '#/components/schemas/RootResponse'

  /status:
    get:
      summary: Device Status
      description: Returns real-time status of the Wi-Fi, uptime, and all pump states.
      responses:
        '200':
          description: OK
          content:
            application/json:
              schema:
                $ref: '#/components/schemas/StatusResponse'
    options:
      summary: CORS preflight
      responses:
        '200':
          description: OK

  /wifi:
    get:
      summary: Open WiFi Management
      description: Starts the WiFiManager management UI on a separate port and redirects the browser there.
      responses:
        '302':
          description: Redirect to the WiFi management UI
        '503':
          description: Device is not currently connected to WiFi
    options:
      summary: CORS preflight
      responses:
        '200':
          description: OK

  /sequence:
    post:
      summary: Execute Sequence
      description: Schedules a series of pump actions to run in sequence or parallel.
      requestBody:
        required: true
        content:
          application/json:
            schema:
              type: object
              required:
                - sequence
              properties:
                sequence:
                  type: array
                  items:
                    $ref: '#/components/schemas/PumpAction'
      responses:
        '200':
          description: Sequence Accepted
          content:
            application/json:
              schema:
                type: object
                properties:
                  accepted:
                    type: boolean
                  scheduled_action_count:
                    type: integer
                  status:
                    $ref: '#/components/schemas/StatusResponse'
        '400':
          description: Invalid Request
    options:
      summary: CORS preflight
      responses:
        '200':
          description: OK

  /stop:
    post:
      summary: Emergency Stop
      description: Immediately stops all active sequences and turns off all pumps.
      responses:
        '200':
          description: Stopped
          content:
            application/json:
              schema:
                $ref: '#/components/schemas/StatusResponse'
    options:
      summary: CORS preflight
      responses:
        '200':
          description: OK

components:
  schemas:
    PumpAction:
      type: object
      required:
        - pump
        - duration_ms
      properties:
        pump:
          type: integer
          description: 1-based index of the pump.
          minimum: 1
          maximum: 4
        start_ms:
          type: integer
          description: Delay in milliseconds before starting this action.
          default: 0
        duration_ms:
          type: integer
          description: How long to run the pump in milliseconds.
          minimum: 1
          maximum: 500000

    RootResponse:
      type: object
      properties:
        name:
          type: string
        routes:
          type: array
          items:
            type: string
        request_shape:
          type: object
        status:
          $ref: '#/components/schemas/StatusResponse'

    StatusResponse:
      type: object
      properties:
        device:
          type: string
        wifi_connected:
          type: boolean
        wifi_mode:
          type: string
        ip:
          type: string
          nullable: true
        configured_pumps_count:
          type: integer
        max_action_duration_ms:
          type: integer
          description: The maximum allowed duration for a single pump action in milliseconds.
        sequence_active:
          type: boolean
        uptime_ms:
          type: integer
        pumps:
          type: array
          items:
            $ref: '#/components/schemas/PumpStatus'

    PumpStatus:
      type: object
      properties:
        pump:
          type: integer
        configured:
          type: boolean
        pin:
          type: integer
        on:
          type: boolean
        pin_health:
          type: string
          enum: [ok, mismatch, unconfigured]
        scheduled:
          type: boolean
        active_actions:
          type: integer
)rawliteral";

#endif
