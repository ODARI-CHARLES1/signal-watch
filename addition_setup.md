
# Signal Watch — ESP32 Edge Impulse + MQTT + Node-RED

## 1. Project Overview

Signal Watch is an ESP32-based signal monitoring system that uses an Edge Impulse machine learning model to classify signals and detect anomalies.

The system uses MQTT to transmit signal samples and inference results to a Node-RED dashboard.

### System Architecture

```text
          WOKWI SIMULATION
        ┌──────────────────────┐
        │       ESP32          │
        │                      │
        │  Signal Generation   │
        │         ↓            │
        │  Edge Impulse Model  │
        │         ↓            │
        │  Classification      │
        │         ↓            │
        │  LCD + LEDs          │
        │         ↓            │
        │      MQTT            │
        └──────────┬───────────┘
                   │
                   │ MQTT
                   ↓
          UBUNTU MOSQUITTO
                   │
                   ↓
              NODE-RED
                   │
                   ↓
           MONITORING DASHBOARD
```

### Technologies

| Component        | Technology           |
| ---------------- | -------------------- |
| Microcontroller  | ESP32                |
| Simulation       | Wokwi for VS Code    |
| Firmware         | PlatformIO / Arduino |
| Machine learning | Edge Impulse         |
| Communication    | MQTT                 |
| MQTT broker      | Mosquitto            |
| Dashboard        | Node-RED             |
| Display          | 20×4 I2C LCD        |

---

## 2. Project Requirements

Install the following software on Ubuntu:

- Visual Studio Code
- PlatformIO IDE extension
- Wokwi for VS Code extension
- Mosquitto MQTT broker
- Node-RED

### Install Mosquitto

```bash
sudo apt update

sudo apt install mosquitto mosquitto-clients -y
```

Enable and start the broker:

```bash
sudo systemctl enable mosquitto

sudo systemctl start mosquitto
```

Check its status:

```bash
sudo systemctl status mosquitto
```

### Configure Mosquitto

Create a configuration file:

```bash
sudo nano /etc/mosquitto/conf.d/signalwatch.conf
```

Add:

```ini
listener 1883 0.0.0.0
allow_anonymous true
```

Restart Mosquitto:

```bash
sudo systemctl restart mosquitto
```

Check the listening port:

```bash
sudo ss -lntp | grep 1883
```

**Security note:** Anonymous access is intended only for a controlled development environment. Do not expose this broker to an untrusted network or the public internet. Configure authentication and firewall restrictions before deployment.

---

## 3. PlatformIO Library Installation

Open your project in VS Code.

Navigate to:

```text
PlatformIO → Project Tasks → General → Build
```

Alternatively, use the PlatformIO terminal.

### Required libraries

| Library           | Purpose                    |
| ----------------- | -------------------------- |
| PubSubClient      | MQTT communication         |
| LiquidCrystal_I2C | LCD interface              |
| WiFi              | ESP32 wireless networking  |
| Edge Impulse SDK  | Machine learning inference |

### Install through platformio.ini

Open `platformio.ini` and add the following dependencies under your ESP32 environment:

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino

monitor_speed = 115200

lib_deps =
    knolleary/PubSubClient@^2.8
    marcoschwartz/LiquidCrystal_I2C@^1.1.4
```

If your existing project uses different library versions or an existing environment, retain those settings and add only the missing dependencies.

### Edge Impulse SDK

The Edge Impulse SDK is normally included in the Arduino library export or generated firmware project.

Your code uses:

```cpp
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
```

Make sure the exported Edge Impulse SDK files are already available to PlatformIO. Do not remove or replace them when adding MQTT libraries.

### Install dependencies

Run:

```bash
pio pkg update
pio run
```

PlatformIO will download the declared libraries and compile the firmware.

---

## 4. Wokwi Configuration

This project uses Wokwi for VS Code with a PlatformIO ESP32 project.

### Project structure

```text
SignalWatch/
│
├── include/
│
├── lib/
│   └── EdgeImpulse/
│
├── src/
│   └── main.cpp
│
├── test/
│
├── platformio.ini
│
├── wokwi.toml
│
├── diagram.json
│
└── README.md
```

Your actual Edge Impulse SDK folder structure may differ depending on the export format.

### Configure wokwi.toml

Create `wokwi.toml` in the project root:

```toml
[wokwi]
version = 1
firmware = ".pio/build/esp32dev/firmware.bin"
elf = ".pio/build/esp32dev/firmware.elf"
```

Build the firmware before starting the simulation:

```bash
pio run
```

### Wokwi Wi-Fi

Use the virtual Wokwi access point:

```cpp
WiFi.begin("Wokwi-GUEST", "", 6);
```

### Connect to Ubuntu Mosquitto

For a local Ubuntu Mosquitto broker, enable the Wokwi Private IoT Gateway in VS Code.

Use the VS Code Command Palette:

```text
F1
→ Enable Private Wokwi IoT Gateway
```

Then configure the MQTT server in your ESP32 code:

```cpp
const char* MQTT_SERVER = "host.wokwi.internal";
const int MQTT_PORT = 1883;
```

This hostname allows the simulated ESP32 to access services running on your Ubuntu computer through the private gateway.

**Important:** The Wokwi public gateway provides internet access but does not provide access to your local Ubuntu network. The private gateway is required for this local Mosquitto setup. Private Gateway availability depends on your Wokwi plan.

---

## 5. MQTT Configuration

The ESP32 publishes two categories of information.

### Topic 1: Signal samples

```text
signalwatch/signal
```

Example MQTT payload:

```json
{
    "index": 0,
    "value": 0.2530
}
```

| Field | Description                |
| ----- | -------------------------- |
| index | Signal sample index        |
| value | Generated signal amplitude |

### Topic 2: Edge Impulse inference

```text
signalwatch/inference
```

Example payload:

```json
{
    "class": "anomaly",
    "confidence": 0.9850
}
```

| Field      | Description                  |
| ---------- | ---------------------------- |
| class      | Predicted class              |
| confidence | Model prediction probability |

Confidence is represented as a decimal between 0 and 1.

For example:

```text
0.9850 = 98.50%
```

---

## 6. Test MQTT Communication

Before connecting Node-RED, test the Mosquitto broker directly.

### Subscribe to signal samples

Open an Ubuntu terminal:

```bash
mosquitto_sub -h localhost -p 1883 -t "signalwatch/signal" -v
```

### Subscribe to inference results

Open another terminal:

```bash
mosquitto_sub -h localhost -p 1883 -t "signalwatch/inference" -v
```

### Publish a test message

```bash
mosquitto_pub \
-h localhost \
-p 1883 \
-t "signalwatch/inference" \
-m '{"class":"normal","confidence":0.95}'
```

You should see the message in the inference subscriber terminal.

---

## 7. Node-RED Integration

Node-RED receives the MQTT messages and processes them for dashboard visualization.

### Start Node-RED

If installed globally:

```bash
node-red
```

Open:

```text
http://localhost:1880
```

### Configure MQTT broker

Add an MQTT input node and configure:

| Setting   | Value                 |
| --------- | --------------------- |
| Server    | localhost             |
| Port      | 1883                  |
| Protocol  | MQTT                  |
| Client ID | signalwatch_dashboard |

### Configure signal subscription

Add an MQTT input node:

```text
Topic: signalwatch/signal
```

Connect it to a JSON node.

Then connect it to a Function node:

```javascript
msg.payload = msg.payload.value;
return msg;
```

Connect the Function node to a chart.

### Configure inference subscription

Add another MQTT input node:

```text
Topic: signalwatch/inference
```

Connect it to a JSON node.

Then connect it to a Function node:

```javascript
msg.payload = {
    class: msg.payload.class,
    confidence: (msg.payload.confidence * 100).toFixed(2)
};

return msg;
```

Use dashboard text, gauge, or chart nodes to display the classification and confidence.

### Suggested dashboard layout

```text
┌──────────────────────────────────────────────┐
│              SIGNAL WATCH                    │
├──────────────────────────────────────────────┤
│                                              │
│  LIVE SIGNAL                                 │
│  ┌────────────────────────────────────────┐  │
│  │                                        │  │
│  │           Signal waveform              │  │
│  │                                        │  │
│  └────────────────────────────────────────┘  │
│                                              │
│  CLASSIFICATION                              │
│  ┌─────────────────────┐                     │
│  │      ANOMALY        │                     │
│  └─────────────────────┘                     │
│                                              │
│  MODEL CONFIDENCE                            │
│  ┌─────────────────────┐                     │
│  │       98.50%        │                     │
│  └─────────────────────┘                     │
│                                              │
└──────────────────────────────────────────────┘
```

---

## 8. Running the Complete System

Follow this sequence:

1. Start Mosquitto on Ubuntu.
2. Start the Wokwi Private IoT Gateway.
3. Start Node-RED.
4. Open the Signal Watch project in VS Code.
5. Build the firmware using PlatformIO.
6. Start the Wokwi simulation.
7. Check the ESP32 serial monitor.
8. Verify MQTT messages in Node-RED.
9. Open the Node-RED dashboard.

### Useful commands

| Task                                 | Command                                              |
| ------------------------------------ | ---------------------------------------------------- |
| Start Mosquitto                      | `sudo systemctl start mosquitto`                   |
| Restart Mosquitto                    | `sudo systemctl restart mosquitto`                 |
| Check Mosquitto                      | `sudo systemctl status mosquitto`                  |
| Build firmware                       | `pio run`                                          |
| Monitor ESP32                        | `pio device monitor`                               |
| Subscribe to all Signal Watch topics | `mosquitto_sub -h localhost -t "signalwatch/#" -v` |
| Start Node-RED                       | `node-red`                                         |

---

## 9. Troubleshooting

### MQTT connection fails

Check:

- Mosquitto is running.
- Port 1883 is listening.
- The Wokwi Private IoT Gateway is enabled.
- MQTT server is set to `host.wokwi.internal`.
- The ESP32 has connected to `Wokwi-GUEST`.

### PlatformIO cannot find PubSubClient

Run:

```bash
pio pkg update
pio run
```

Check that `knolleary/PubSubClient` is declared under `lib_deps`.

### Edge Impulse header not found

Check that the exported Edge Impulse SDK is present in the project and its include paths are available to the compiler.

### Node-RED receives no messages

Check the MQTT input node's broker configuration and verify that the subscribed topic matches the ESP32 publishing topic exactly.

### LCD does not display

Check:

- LCD I2C address (default in this project: `0x27`).
- SDA and SCL wiring.
- LCD power and ground.
- LiquidCrystal_I2C library installation.

---

## 10. Future Development

Potential improvements:

- Real sensor input instead of simulated signal generation.
- Continuous waveform streaming.
- MQTT reconnection without blocking inference.
- Signal buffering and batch transmission.
- Historical anomaly logging.
- Node-RED alarm notifications.
- Database integration for long-term signal storage.
- Web-based monitoring dashboard.
- Remote monitoring and device management.
- Secure MQTT authentication and TLS.

---

## References

- [Wokwi ESP32 Wi-Fi Networking](https://docs.wokwi.com/guides/esp32-wifi)
- [Wokwi VS Code PlatformIO Projects](https://docs.wokwi.com/vscode/platformio)
- [Wokwi Project Configuration](https://docs.wokwi.com/vscode/project-config)
- [PlatformIO Library Dependencies](https://docs.platformio.org/en/latest/projectconf/sections/env/options/library/lib_deps.html)
- [Mosquitto Documentation](https://mosquitto.org/documentation/)
- [PubSubClient Library](https://github.com/knolleary/pubsubclient)
- [Node-RED Documentation](https://nodered.org/docs/)

---

**Project:** Signal Watch
**Platform:** ESP32
**Machine Learning:** Edge Impulse
**Communication:** MQTT
**Broker:** Mosquitto
**Visualization:** Node-RED
**Development Environment:** VS Code + PlatformIO + Wokwi
