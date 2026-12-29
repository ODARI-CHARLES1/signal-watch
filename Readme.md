# Signal Watch — TinyML Anomaly Detection on ESP32

An end-to-end embedded machine learning (TinyML) project that detects time-series signal anomalies directly on an **ESP32-WROOM-32**microcontroller using **Edge Impulse**,**Wokwi**  and **PlatformIO**.


The system classifies live 50 Hz waveform streams into two states:

* **`normal`**: Smooth periodic sine wave with minor background noise ($\pm 1.05$ amplitude).
* **`anomaly`**: Chaotic high-amplitude random spikes ($\pm 2.50$ amplitude).

---

## Table of Contents

1. [Hardware &amp; Software Stack](#hardware--software-stack)
2. [Project Architecture &amp; Workflow](#project-architecture--workflow)
3. [Environment &amp; Tooling Setup (Linux)](#environment--tooling-setup-linux)
4. [Step 1: Synthetic Data Generation &amp; Acquisition](#step-1-synthetic-data-generation--acquisition)
5. [Step 2: Impulse Design &amp; Feature Extraction](#step-2-impulse-design--feature-extraction)
6. [Step 3: Model Training &amp; Validation](#step-3-model-training--validation)
7. [Step 4: C++ Library Deployment &amp; PlatformIO Integration](#step-4-c-library-deployment--platformio-integration)
8. [Step 5: Running Live On-Device Inference &amp; Results](#step-5-running-live-on-device-inference--results)
9. [Key Engineering Challenges Solved](#key-engineering-challenges-solved)

---
![normal test](/images/normal_test.png)

## Hardware & Software Stack

* **Microcontroller:** Espressif ESP32-WROOM-32 (`esp32dev`, 240 MHz dual-core, 320 KB RAM, 4 MB Flash)
* **Build System & IDE:** PlatformIO Core (`v6.2.0`) on Linux / VS Code (`framework-arduinoespressif32 @ 3.3.12`)
* **Python Environment:** Isolated virtual environment (`signal.venv`) with `requirements.txt`
* **ML Platform:** Edge Impulse Studio & Edge Impulse CLI (`edge-impulse-data-forwarder`)
* **Inference Engine:** TensorFlow Lite for Microcontrollers with Edge Impulse EON™ Compiler[cite: 2]

---

## Project Architecture & Workflow

```text
┌─────────────────────────┐      USB Serial (50 Hz)      ┌──────────────────────────┐
│  ESP32 Signal Generator │ ───────────────────────────► │ Edge Impulse Data        │
│  (normal vs. anomaly)   │                              │ Forwarder CLI            │
└─────────────────────────┘                              └────────────┬─────────────┘
                                                                      │
                                                                      ▼
┌─────────────────────────┐      C++ Library Export      ┌──────────────────────────┐
│  ESP32 Live Inference   │ ◄─────────────────────────── │ Edge Impulse Studio      │
│  (DSP + Neural Network) │                              │ Spectral Analysis + NN   │
└─────────────────────────┘                              └──────────────────────────┘
```

---

## Environment & Tooling Setup (Linux)

### 1. Create the Project & Python Virtual Environment (`signal.venv`)

Create the project workspace, set up an isolated Python virtual environment so PlatformIO dependencies stay contained, and activate it:

```bash
mkdir -p ~/Desktop/Workspace/signal-watch && cd ~/Desktop/Workspace/signal-watch
python3 -m venv signal.venv
source signal.venv/bin/activate
```

### 2. Install & Initialize PlatformIO Core

With `signal.venv` active, install PlatformIO Core from `requirements.txt` and initialize the `esp32dev` project structure:

```bash
pip install --upgrade pip
pip install -r requirements.txt
pio project init --board esp32dev
```

### 3. Install Edge Impulse CLI (`edge-impulse-data-forwarder`)

Edge Impulse's data forwarder runs on Node.js (`v16+`). Install the CLI tools globally:

```bash
npm install -g edge-impulse-cli
```

Verify the installation:

```bash
edge-impulse-data-forwarder --version
```

### 4. Grant Linux USB Serial Port Permissions

Add your Linux user to the `dialout` group so PlatformIO and `edge-impulse-data-forwarder` can access `/dev/ttyUSB0` or `/dev/ttyACM0` without `sudo`:

```bash
sudo usermod -a -G dialout $USER
```

*(Log out and back in—or run `newgrp dialout`—for group membership to take effect.)*

---

## Step 1: Synthetic Data Generation & Acquisition

To establish a reproducible signal baseline without external analog hardware, the ESP32 was programmed to generate synthetic waveform data at **50 Hz** (one sample every `20 ms`) and stream it over USB Serial (`115200` baud).

1. **Data Collection Firmware:** Flashed a toggleable signal generator sketch (`DATA_MODE 0` for `normal` sine waves, `DATA_MODE 1` for `anomaly` spikes) via PlatformIO:

```bash
pio run -t upload
```

2. **Data Streaming:** Closed the serial monitor and started the Edge Impulse CLI forwarder:

```bash
edge-impulse-data-forwarder
```

* **Project:** `Signal Watch`
* **Sensor Axis:** `sim_val`
* **Sampling Frequency:** `50 Hz`

3. **Dataset Split:** Recorded ~40–50 seconds (10-second windows) for both `normal` and `anomaly` labels, followed by an **80% / 20% train/test split** in Edge Impulse Studio.

---

## Step 2: Impulse Design & Feature Extraction

In Edge Impulse Studio, the processing pipeline was configured for time-series frequency analysis:

* **Input Block (Time Series Data):**
* **Axis:** `sim_val`
* **Window Size:** `1000 ms` (50 samples per inference window)
* **Window Increase:** `250 ms`
* **Frequency:** `50 Hz`
* **Processing Block (Spectral Analysis):**
* **Scale Axes:** `1` (raw values already sit cleanly within `[-2.5, +2.5]`, preserving amplitude and power separation between smooth waves and spikes).
* **Filter & FFT:** Converts time-domain windows into frequency power spectral density features.

---

## Step 3: Model Training & Validation

* **Architecture:** Fully Connected Neural Network (Dense layers: 20 neurons → 10 neurons → 2 output classes).
* **Hyperparameters:** `30` training cycles, learning rate `0.0005`.
* **Performance:** Achieved near-100% classification accuracy on both validation and holdout test sets with distinct cluster separation in Feature Explorer.
* **Export:** Built and downloaded as a standalone **C++ Library** (`signal-watch-cpp-mcu-v2-impulse-#1.zip`) with the **EON™ Compiler** enabled to minimize Flash and RAM footprint.

---

## Step 4: C++ Library Deployment & PlatformIO Integration

### Directory Structure

```text
signal-watch/
├── images/
│   ├── anomaly_test.png
│   └── normal_test.png
├── include/
├── lib/
│   └── SignalWatch/
│       ├── edge-impulse-sdk/
│       ├── model-parameters/
│       └── tflite-model/
├── signal.venv/
├── src/
│   └── main.cpp
├── test/
├── .gitignore
├── platformio.ini
├── Readme.md
└── requirements.txt
```

### `platformio.ini` Configuration

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
build_flags =
    -std=gnu++14
    -I lib/SignalWatch
    -I lib/SignalWatch/edge-impulse-sdk
    -I lib/SignalWatch/model-parameters
    -I lib/SignalWatch/tflite-model
build_src_filter =
    +<*>
    +<../lib/SignalWatch/edge-impulse-sdk/**/*.cpp>
    +<../lib/SignalWatch/edge-impulse-sdk/**/*.cc>
    +<../lib/SignalWatch/edge-impulse-sdk/**/*.c>
    +<../lib/SignalWatch/tflite-model/**/*.cpp>
    -<../lib/SignalWatch/edge-impulse-sdk/porting/espressif/ESP-NN/**>
    -<../lib/SignalWatch/edge-impulse-sdk/porting/stm32-cubeai/**>
    -<../lib/SignalWatch/edge-impulse-sdk/porting/synaptics/**>
    -<../lib/SignalWatch/edge-impulse-sdk/porting/ti/**>
    -<../lib/SignalWatch/edge-impulse-sdk/porting/zephyr/**>
```

---

## Step 5: Running Live On-Device Inference & Results

1. Set `#define TEST_MODE 0` (normal wave) or `#define TEST_MODE 1` (anomaly spikes) in `src/main.cpp`.
2. Build, flash, and open the serial monitor:

```bash
pio run -t upload && pio device monitor
```

### Normal Signal Test (`TEST_MODE 0`)
![normal test](/images/normal_test.png)

When streaming the periodic sine wave, the ESP32 executes DSP and neural network inference in ~3 ms per window and outputs high confidence (`~0.99`) for `normal`:

```text
Signal Watch Live Inference Ready
DSP: 2 ms | Classification: 1 ms -> anomaly: 0.01  normal: 0.99
```

### Anomaly Signal Test (`TEST_MODE 1`)
![normal test](/images/anomaly_test.png)

When switched to chaotic high-amplitude spikes, the classifier immediately shifts confidence (`~0.99`) to `anomaly`:

```text
DSP: 2 ms | Classification: 1 ms -> anomaly: 0.99  normal: 0.01
```

---

## Key Engineering Challenges Solved

| Issue Encountered                                                   | Root Cause                                                                                                                                            | Resolution                                                                                                                                    |
| ------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------- |
| **`No such file or directory` for `ei_run_classifier.h**`       | Bare C++ exports lack a top-level Arduino `*_inferencing.h` header, causing PlatformIO's Library Dependency Finder (LDF) to skip nested subfolders. | Explicitly added `-I lib/SignalWatch` and subfolders to `build_flags` and included `"edge-impulse-sdk/classifier/ei_run_classifier.h"`. |
| **`undefined reference to ei_printf`**                      | Standalone C++ exports require a platform-specific print hook for SDK debug output.                                                                   | Implemented `void ei_printf(const char *format, ...)` in `src/main.cpp` routing formatted strings to `Serial.write()`.                  |
| **`multiple definition of esp_nn_fully_connected_s8_ansi`** | Arduino ESP32 core (`v3.3.12`) already links `libespressif__esp-nn.a`, colliding with Edge Impulse's bundled copy of `ESP-NN`.                  | Excluded `edge-impulse-sdk/porting/espressif/ESP-NN/**` (along with unused MCU porting folders) via `build_src_filter`.                   |
| **`undefined reference to tflite::MicroContext`**           | TensorFlow Lite Micro source files use the `.cc` extension, which was initially omitted from custom source filters.                                 | Added `+<../lib/SignalWatch/edge-impulse-sdk/**/*.cc>` to `build_src_filter` and ran `pio run -t clean`.                                |
