#include <Arduino.h>
#include <stdarg.h>
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"

// Toggle between 0 (normal sine wave) and 1 (anomaly spikes) to test live inference
#define TEST_MODE 1

float buffer[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE] = { 0 };
float phase = 0.0;

// Required by the bare C++ Edge Impulse SDK for logging
void ei_printf(const char *format, ...) {
  static char print_buf[1024] = { 0 };
  va_list args;
  va_start(args, format);
  int r = vsnprintf(print_buf, sizeof(print_buf), format, args);
  va_end(args);
  if (r > 0) Serial.write(print_buf);
}

void setup() {
  Serial.begin(115200);
  while (!Serial);
  Serial.println("Signal Watch Live Inference Ready");
}

void loop() {
  // 1. Fill the inference buffer at the exact training sample rate (50 Hz)
  for (size_t ix = 0; ix < EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE; ix++) {
    uint64_t next_tick = micros() + (EI_CLASSIFIER_INTERVAL_MS * 1000);

    if (TEST_MODE == 0) {
      float noise = (random(-50, 51)) / 1000.0;
      buffer[ix] = sin(phase) + noise;
      phase += 0.2;
    } else {
      buffer[ix] = (random(-2500, 2501)) / 1000.0;
    }

    while (micros() < next_tick) {
      // Wait for exact 20 ms sample interval
    }
  }

  // 2. Wrap the buffer into an Edge Impulse signal struct
  signal_t signal;
  int err = numpy::signal_from_buffer(buffer, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, &signal);
  if (err != 0) {
    Serial.printf("Failed to create signal (%d)\n", err);
    return;
  }

  // 3. Run the neural network classifier
  ei_impulse_result_t result = { 0 };
  err = run_classifier(&signal, &result, false);
  if (err != EI_IMPULSE_OK) {
    Serial.printf("Failed to run classifier (%d)\n", err);
    return;
  }

  // 4. Print live prediction probabilities
  Serial.printf("DSP: %d ms | Classification: %d ms -> ", result.timing.dsp, result.timing.classification);
  for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
    Serial.printf("%s: %.2f  ", result.classification[ix].label, result.classification[ix].value);
  }
  Serial.println();
}