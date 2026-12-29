
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <LiquidCrystal_I2C.h>
#include <stdarg.h>
#include <math.h>
#include <string.h>

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"

// =====================================================
// CONFIGURATION
// =====================================================

#define TEST_MODE 1

#define ANOMALY_LED_PIN 0
#define NORMAL_LED_PIN 15

#define NORMAL_LABEL "normal"

// WiFi - Wokwi
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// MQTT - HiveMQ
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;

// MQTT Topics
const char* signal_topic =
    "signalwatch/odari/signal";

const char* inference_topic =
    "signalwatch/odari/inference";

// =====================================================
// OBJECTS
// =====================================================

WiFiClient espClient;
PubSubClient client(espClient);

LiquidCrystal_I2C lcd(0x27, 20, 4);

// =====================================================
// GLOBAL VARIABLES
// =====================================================

float buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE] = {0};

float phase = 0.0;

char predictedLabel[32] = "Waiting...";
float confidence = 0.0;

// =====================================================
// EDGE IMPULSE LOGGING
// =====================================================

void ei_printf(const char *format, ...) {

    static char print_buf[1024] = {0};

    va_list args;
    va_start(args, format);

    int r = vsnprintf(
        print_buf,
        sizeof(print_buf),
        format,
        args
    );

    va_end(args);

    if (r > 0) {
        Serial.write(print_buf);
    }
}

// =====================================================
// LCD BOOT MESSAGE
// =====================================================

void showBootMessage(
    const char* line1,
    const char* line2,
    const char* line3
) {

    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("SIGNAL WATCH");

    lcd.setCursor(0, 1);
    lcd.print(line1);

    lcd.setCursor(0, 2);
    lcd.print(line2);

    lcd.setCursor(0, 3);
    lcd.print(line3);
}

// =====================================================
// WIFI CONNECTION
// =====================================================

bool connectWiFi() {

    Serial.println("Connecting to WiFi...");

    showBootMessage(
        "WiFi Connecting...",
        "Network: Wokwi",
        "Please wait..."
    );

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    int attempts = 0;

    while (
        WiFi.status() != WL_CONNECTED &&
        attempts < 30
    ) {

        Serial.print(".");

        lcd.setCursor(0, 3);
        lcd.print("Attempt: ");
        lcd.print(attempts + 1);
        lcd.print("       ");

        delay(500);

        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println("\nWiFi Connected!");

        Serial.print("IP Address: ");
        Serial.println(WiFi.localIP());

        showBootMessage(
            "WiFi: CONNECTED",
            "Network: Wokwi",
            "IP Assigned"
        );

        delay(1500);

        return true;

    } else {

        Serial.println("\nWiFi Connection Failed!");

        showBootMessage(
            "WiFi: FAILED",
            "Check Connection",
            "Retry Required"
        );

        delay(1500);

        return false;
    }
}

// =====================================================
// MQTT CONNECTION
// =====================================================

void reconnectMQTT() {

    while (!client.connected()) {

        if (WiFi.status() != WL_CONNECTED) {

            if (!connectWiFi()) {
                delay(2000);
                continue;
            }
        }

        Serial.print("Connecting to MQTT...");

        showBootMessage(
            "MQTT Connecting...",
            "Broker: HiveMQ",
            "Please wait..."
        );

        String clientId = "SignalWatch-";
        clientId += String(random(0xffff), HEX);

        if (client.connect(clientId.c_str())) {

            Serial.println("Connected to HiveMQ!");

            showBootMessage(
                "MQTT: CONNECTED",
                "HiveMQ Online!",
                "Connection Ready"
            );

            delay(1500);

        } else {

            Serial.print("MQTT Failed. State: ");
            Serial.println(client.state());

            lcd.setCursor(0, 3);
            lcd.print("Retrying in 2 sec");

            delay(2000);
        }
    }
}

// =====================================================
// GENERATE SIGNAL
// =====================================================

void generateSignal() {

    for (
        size_t ix = 0;
        ix < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
        ix++
    ) {

        uint64_t next_tick =
            micros() + (EI_CLASSIFIER_INTERVAL_MS * 1000);

        if (TEST_MODE == 0) {

            // Normal sine wave with noise

            float noise = random(-50, 51) / 1000.0;

            buffer[ix] = sin(phase) + noise;

            phase += 0.2;

        } else {

            // Simulated anomaly signal

            buffer[ix] = random(-2500, 2501) / 1000.0;
        }

        // Maintain the training sample interval

        while (micros() < next_tick) {
            // Wait
        }
    }
}

// =====================================================
// EDGE IMPULSE INFERENCE
// =====================================================

bool runInference() {

    signal_t signal;

    int err = numpy::signal_from_buffer(
        buffer,
        EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE,
        &signal
    );

    if (err != 0) {

        Serial.printf(
            "Signal creation failed: %d\n",
            err
        );

        return false;
    }

    ei_impulse_result_t result = {0};

    err = run_classifier(&signal, &result, false);

    if (err != EI_IMPULSE_OK) {

        Serial.printf(
            "Classifier failed: %d\n",
            err
        );

        return false;
    }

    // Find highest probability class

    confidence = 0.0;

    strcpy(predictedLabel, "unknown");

    for (
        size_t ix = 0;
        ix < EI_CLASSIFIER_LABEL_COUNT;
        ix++
    ) {

        float probability =
            result.classification[ix].value;

        Serial.printf(
            "%s: %.4f\n",
            result.classification[ix].label,
            probability
        );

        if (probability > confidence) {

            confidence = probability;

            strncpy(
                predictedLabel,
                result.classification[ix].label,
                sizeof(predictedLabel) - 1
            );

            predictedLabel[
                sizeof(predictedLabel) - 1
            ] = '\0';
        }
    }

    Serial.println("-------------------------");

    Serial.print("Predicted Class: ");
    Serial.println(predictedLabel);

    Serial.print("Confidence: ");
    Serial.println(confidence);

    Serial.printf(
        "DSP: %d ms | Classification: %d ms\n",
        result.timing.dsp,
        result.timing.classification
    );

    return true;
}

// =====================================================
// LED INDICATION
// =====================================================

void updateLEDs() {

    bool isNormal =
        strcmp(predictedLabel, NORMAL_LABEL) == 0;

    if (isNormal) {

        digitalWrite(NORMAL_LED_PIN, HIGH);
        digitalWrite(ANOMALY_LED_PIN, LOW);

    } else {

        digitalWrite(NORMAL_LED_PIN, LOW);
        digitalWrite(ANOMALY_LED_PIN, HIGH);
    }
}

// =====================================================
// LCD INFERENCE DISPLAY
// =====================================================

void updateLCD() {

    char line[21];

    // Row 1: Predicted class

    snprintf(
        line,
        sizeof(line),
        "Class: %-13.13s",
        predictedLabel
    );

    lcd.setCursor(0, 1);
    lcd.print(line);

    // Row 2: Confidence

    snprintf(
        line,
        sizeof(line),
        "Confidence: %6.2f%%",
        confidence * 100.0
    );

    lcd.setCursor(0, 2);
    lcd.print(line);

    // Row 0: System status

    lcd.setCursor(0, 0);
    lcd.print("SIGNAL WATCH [LIVE] ");

    // Row 3: MQTT status

    lcd.setCursor(0, 3);

    if (client.connected()) {
        lcd.print("MQTT: CONNECTED     ");
    } else {
        lcd.print("MQTT: DISCONNECTED  ");
    }
}

// =====================================================
// MQTT: PUBLISH SIGNAL
// =====================================================

void publishSignal() {

    if (!client.connected()) {
        reconnectMQTT();
    }

    for (
        size_t ix = 0;
        ix < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE;
        ix++
    ) {

        client.loop();

        char jsonBuffer[100];

        snprintf(
            jsonBuffer,
            sizeof(jsonBuffer),
            "{\"index\":%u,\"value\":%.4f}",
            (unsigned int)ix,
            buffer[ix]
        );

        bool published = client.publish(
            signal_topic,
            jsonBuffer
        );

        if (!published) {
            Serial.println("Signal publish failed!");
        }
    }
}

// =====================================================
// MQTT: PUBLISH INFERENCE
// =====================================================

void publishInference() {

    if (!client.connected()) {
        reconnectMQTT();
    }

    char jsonBuffer[150];

    snprintf(
        jsonBuffer,
        sizeof(jsonBuffer),
        "{\"class\":\"%s\",\"confidence\":%.4f}",
        predictedLabel,
        confidence
    );

    bool published = client.publish(
        inference_topic,
        jsonBuffer
    );

    Serial.print("Inference MQTT: ");
    Serial.println(jsonBuffer);

    if (published) {
        Serial.println("Inference published successfully!");
    } else {
        Serial.println("Inference publish failed!");
    }
}

// =====================================================
// SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    randomSeed(esp_random());

    // Configure LEDs

    pinMode(ANOMALY_LED_PIN, OUTPUT);
    pinMode(NORMAL_LED_PIN, OUTPUT);

    digitalWrite(ANOMALY_LED_PIN, LOW);
    digitalWrite(NORMAL_LED_PIN, LOW);

    // Initialize LCD

    lcd.init();
    lcd.backlight();

    showBootMessage(
        "System Starting...",
        "Edge Impulse AI",
        "Initializing..."
    );

    delay(2000);

    // Connect WiFi

    bool wifiConnected = connectWiFi();

    // Configure MQTT

    client.setServer(mqtt_server, mqtt_port);
    client.setKeepAlive(60);

    // Connect MQTT only if WiFi succeeds

    if (wifiConnected) {
        reconnectMQTT();
    }

    // Initial ready screen

    showBootMessage(
        "System Ready!",
        "Waiting for Signal",
        client.connected()
            ? "MQTT: CONNECTED"
            : "MQTT: OFFLINE"
    );

    Serial.println("Signal Watch Ready!");

    delay(2000);

    // Display initial inference screen

    updateLCD();
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

    // Maintain WiFi

    if (WiFi.status() != WL_CONNECTED) {

        connectWiFi();
    }

    // Maintain MQTT

    if (!client.connected()) {

        reconnectMQTT();
    }

    client.loop();

    // 1. Generate signal

    generateSignal();

    // 2. Run inference

    bool inferenceSuccess = runInference();

    if (inferenceSuccess) {

        // 3. Update LEDs

        updateLEDs();

        // 4. Update LCD

        updateLCD();

        // 5. Publish signal waveform

        publishSignal();

        // 6. Publish inference result

        publishInference();
    }

    client.loop();

    Serial.println("================================");
}
