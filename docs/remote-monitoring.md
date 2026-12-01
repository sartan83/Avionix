# Remote Telemetry Monitoring (WebSocket)

Avionix includes an optional `TelemetryPublisher` adapter (`src/core/telemetrypublisher.{h,cpp}`) that subscribes to `TelemetryModel::updated` and broadcasts engine telemetry snapshots over WebSockets using `QWebSocketServer`.

## Building

Qt WebSockets is an optional dependency in `CMakeLists.txt`. When `Qt5::WebSockets` or `Qt6::WebSockets` is found, `avionix_core` links it and defines `AVIONIX_HAVE_WEBSOCKETS`. When absent, `TelemetryPublisher` compiles as a no-op stub (`TelemetryPublisher::isSupported()` returns `false`).

## C++ Usage

```cpp
TelemetryPublisher publisher(&telemetryModel);
publisher.setMaxRateHz(20); // default: 20 msgs/s (0 disables throttling)
publisher.start(8765);      // binds to 127.0.0.1 by default
```

Updates arriving faster than `maxRateHz()` are coalesced to the latest `TelemetrySnapshot` so clients always converge on the most recent state without falling behind.

## Wire Protocol (v1)

All messages are compact UTF-8 JSON text frames.

### 1. Handshake (`hello`)

Sent immediately when a client connects, followed by the current snapshot (`sample`):

```json
{
  "type": "hello",
  "version": 1,
  "sensors": [
    {"key": "oil_pressure", "label": "OIL PRESSURE", "max": 1000},
    {"key": "oil_temperature", "label": "OIL TEMPERATURE", "max": 400}
  ]
}
```

### 2. Telemetry Snapshot (`sample`)

Broadcast on `TelemetryModel::updated` (subject to `maxRateHz()`):

```json
{
  "type": "sample",
  "counter": 42,
  "ts": 1700000000123,
  "values": {
    "oil_pressure": 512.5,
    "oil_temperature": 180.0
  },
  "errors": {
    "oil_pressure": 0,
    "oil_temperature": 0
  }
}
```

- `counter`: 8-bit frame counter (`0..255`).
- `ts`: milliseconds since Unix epoch (UTC).
- `values`: numeric reading for every sensor in `Telemetry::sensors()`.
- `errors`: `0` (OK) or `1` (fault active) for every sensor.

## Standalone Monitor Page

Open `tools/ws_monitor.html` directly in any browser (no web server required) and click **Connect**. You can pre-fill the endpoint with a query parameter:

```text
file:///path/to/Avionix/tools/ws_monitor.html?url=ws://127.0.0.1:8765
```

## Security and Exposing on the LAN

`TelemetryPublisher::start()` binds to **`QHostAddress::LocalHost` (`127.0.0.1`) by default** because the embedded server uses plaintext `ws://` without authentication.

To monitor from another machine on your network:

1. **Recommended — SSH port forwarding (no LAN bind required):**
   Keep Avionix bound to `127.0.0.1` and forward the port from the monitoring workstation:
   ```bash
   ssh -L 8765:127.0.0.1:8765 user@avionix-host
   ```
   Then open `tools/ws_monitor.html` on the workstation and connect to `ws://127.0.0.1:8765`.

2. **Reverse proxy with TLS (`wss://`) and authentication:**
   Keep Avionix bound to `127.0.0.1:8765` and terminate TLS/auth in front of it (for example, Caddy or nginx proxying `wss://` to `http://127.0.0.1:8765`).

3. **Direct LAN bind (trusted isolated networks only):**
   Pass `QHostAddress::Any` (or a specific interface address such as `QHostAddress("192.168.1.50")`) to `start(8765, address)` and open TCP port `8765` in the host firewall. Connect `tools/ws_monitor.html` to `ws://<host-ip>:8765`.
