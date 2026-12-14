# Homelab Client

The device agent for **Homelab Manager**. It runs on each monitored machine and talks to the backend over MQTT:

- **Status:** reports `online` / `offline` so the dashboard always knows whether the device is up, including after a crash.
- **Telemetry:** sends CPU, memory, disk and uptime readings on a fixed interval.

```
Homelab Client ──MQTT──▶ Mosquitto broker ──MQTT──▶ Homelab API ──▶ Dashboard
```

Written in C++20 with [Eclipse Paho MQTT C++](https://github.com/eclipse-paho/paho.mqtt.cpp) and [nlohmann/json](https://json.nlohmann.me/). Dependencies come from vcpkg (included as a git submodule).

| Platform | Status |
| --- | --- |
| Linux | Supported |
| Windows | Builds; telemetry readers not implemented yet |
| macOS | Builds; telemetry readers not implemented yet |

---

## Requirements (Linux)

```bash
sudo apt install build-essential cmake ninja-build pkg-config git curl zip unzip tar
```

- A C++20 compiler with `<format>` support: **GCC 13 or newer** (`g++ --version`).
- CMake **3.21** or newer.
- A running MQTT broker, see the `Homelab-broker` repository or `docker-compose.yml` in the app folder.

The folder path must not contain spaces: OpenSSL (a Paho dependency) fails to build inside a path with spaces.

## Build

```bash
# 1. Clone with the vcpkg submodule
git clone --recurse-submodules https://github.com/ShadowCode07/Homelab-client.git
cd Homelab-client
# (already cloned without it? run: git submodule update --init)

# 2. Bootstrap vcpkg once
./vcpkg/bootstrap-vcpkg.sh

# 3. Configure and build
cmake --preset linux-debug
cmake --build --preset linux-debug
```

The first configure takes a while, because vcpkg builds Paho, OpenSSL and nlohmann-json from source. Later builds are fast.

The binary ends up in `out/build/linux-debug/HomelabClient`.

## Configuration

The agent reads `agent.json`. Copy the example and fill in your device ID:

```bash
cp agent.example.json agent.json
```

```json
{
  "brokerHost": "localhost",
  "brokerPort": 1883,
  "deviceId": "00000000-0000-0000-0000-000000000000",
  "drivesPaths": [],
  "sendIntervalSeconds": 30
}
```

| Key | Required | Default | Description |
| --- | --- | --- | --- |
| `brokerHost` | no | `localhost` | Hostname or IP of the MQTT broker |
| `brokerPort` | no | `1883` | Broker port |
| `deviceId` | **yes** | – | The device's GUID. Register the device in the dashboard, then copy its ID from the device page. |
| `drivesPaths` | no | `[]` | Mount points to report. Empty = detect them automatically. Filled = report exactly these. |
| `sendIntervalSeconds` | no | `30` | Seconds between telemetry messages. Minimum **5**. |

The agent refuses to start if the file can't be read, `deviceId` is missing or isn't a GUID, or `sendIntervalSeconds` is below 5.

**Automatic disk detection** reads `/proc/mounts` and keeps real devices (`/dev/...`) and network or ZFS filesystems (`nfs`, `nfs4`, `cifs`, `zfs`). Loop devices (snaps) are skipped. If a disk is missing or one too many shows up, list the mount points in `drivesPaths` yourself.

## Run

```bash
./out/build/linux-debug/HomelabClient            # uses ./agent.json
./out/build/linux-debug/HomelabClient /path/to/agent.json
```

Stop it with **Ctrl+C** or `kill <pid>`. Both send `offline` before disconnecting.

---

## MQTT contract

### Status: `homelab/{deviceId}/status`

| | |
| --- | --- |
| Payload | `online` or `offline` |
| QoS | 1 |
| Retained | yes |

- `online` is sent on every (re)connect.
- `offline` is sent on a clean shutdown (Ctrl+C, `kill`, `systemctl stop`).
- If the agent crashes or loses its connection, the broker publishes `offline` itself through the **Last Will**, after about 1.5 × the keep-alive (10 s).

Status is **retained**, so a client that subscribes later immediately sees each device's current state.

### Telemetry: `homelab/{deviceId}/telemetry`

| | |
| --- | --- |
| Payload | JSON, see below |
| QoS | 0 |
| Retained | no |
| Interval | `sendIntervalSeconds` |

```json
{
  "timestamp": "2026-12-14T14:30:00Z",
  "uptimeSeconds": 86400,
  "cpuPercent": 12.5,
  "memory": { "totalBytes": 16777216000, "availableBytes": 8388608000 },
  "disks": [
    { "path": "/", "totalBytes": 500000000000, "availableBytes": 200000000000 }
  ]
}
```

| Field | Type | Notes |
| --- | --- | --- |
| `timestamp` | string | ISO 8601 UTC, taken on the device when the sample is built |
| `uptimeSeconds` | number or `null` | Seconds since boot |
| `cpuPercent` | number or `null` | Average CPU use since the previous sample |
| `memory` | object or `null` | `totalBytes`, `availableBytes` |
| `disks` | array | One entry per mount point; always present, may be empty |

**Failed reads:** a value that can't be read is sent as `null`, so one failing reader doesn't hide the others. A disk that can't be read is left out of `disks`.

**Why QoS 0 and not retained:** each sample replaces the previous one 30 s later. A lost sample doesn't matter, and a retained one would show old numbers as if they were current to anyone who subscribes later.

## Checking it works

With the broker running:

```bash
# watch everything the agent sends
mosquitto_sub -h localhost -t 'homelab/#' -v
```

- Start the agent: `online` on the status topic, then a telemetry JSON every interval.
- Ctrl+C: `offline` straight away.
- `kill -9 <pid>`: `offline` after ~15 s (the Last Will).
- Restart `mosquitto_sub`: status shows up immediately (retained), telemetry doesn't (not retained).

[MQTT Explorer](https://mqtt-explorer.com/) shows the same as a tree. To remove a stale retained message, publish an empty retained message to that topic:

```bash
mosquitto_pub -h localhost -t 'homelab/<deviceId>/status' -r -n
```

## Project structure

```
src/
  main.cpp               startup, config, main loop, clean shutdown
  agentConfig.*          loads and validates agent.json
  mqttConnection.*       Paho client: connect, Last Will, reconnect, publish
  telemetry.h            platform-neutral reader interface (CPU, memory, disk, uptime)
  telemetryCommon.cpp    readers that work on every OS (CPU %, disk space)
  telemetryLinux.cpp     Linux readers: /proc/stat, /proc/meminfo, /proc/uptime, /proc/mounts
  telemetryWindows.cpp   placeholder
  telemetryMacOS.cpp     placeholder
  telemetryPayload.*     builds the telemetry JSON, keeps the previous CPU sample
```

CMake compiles exactly one of the `telemetry<OS>.cpp` files, chosen by the target platform.
