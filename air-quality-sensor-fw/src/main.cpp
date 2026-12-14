#include <Arduino.h>
#include <Wire.h>

#include "Connectivity.h"
#include "DataStore.h"
#include "Display.h"
#include "Sampler.h"
#include "SerialCom.h"
#include "common.h"

#define DEBUG_ENABLE_MAIN 1
#if ((DEBUG_ENABLE_MAIN == 1) && (ENABLE_DEBUG_OUTPUT == 1))
#define DEBUG_INFO(f, ...) debugPrint("[INF][Main]", f, ##__VA_ARGS__)
#define DEBUG_ERROR(f, ...) debugPrint("[ERR][Main]", f, ##__VA_ARGS__)
#else
#define DEBUG_INFO(...)
#define DEBUG_ERROR(...)
#endif

namespace {

constexpr uint32_t kManualWindowOverrideDurationMillis = 30000;
constexpr uint32_t kWindowOpenCo2ThresholdPpm = 1000;
constexpr uint32_t kWindowCloseCo2ThresholdPpm = 700;

constexpr uint32_t kWindowStateFeedbackTimeoutMillis = 3000;
constexpr uint8_t kServiceButtonPin = 4;
constexpr uint32_t kButtonDebounceMillis = 30;
constexpr uint32_t kWifiLongPressMillis = 3000;

Sampler sampler;
SerialCom serialCom;
bool windowOpen = false;
bool hasWindowStateCommand = false;
bool commandedWindowOpen = false;
uint32_t lastWindowStateSendMillis = 0;
bool hasDisplayedWindowState = false;
bool displayedWindowOpen = false;
bool rawServiceButtonPressed = false;
bool stableServiceButtonPressed = false;
bool longPressHandled = false;
uint32_t lastRawButtonChangeMillis = 0;
uint32_t buttonPressedAtMillis = 0;
uint32_t manualWindowOverrideStartedMillis = 0;
bool manualWindowOverrideActive = false;

void initializeServiceButton() {
  pinMode(kServiceButtonPin, INPUT_PULLUP);
  rawServiceButtonPressed = digitalRead(kServiceButtonPin) == LOW;
  stableServiceButtonPressed = rawServiceButtonPressed;
  lastRawButtonChangeMillis = millis();
  if (stableServiceButtonPressed) {
    buttonPressedAtMillis = lastRawButtonChangeMillis;
  }
}

void updateServiceButton(uint32_t now) {
  const bool buttonPressed = digitalRead(kServiceButtonPin) == LOW;
  if (buttonPressed != rawServiceButtonPressed) {
    rawServiceButtonPressed = buttonPressed;
    lastRawButtonChangeMillis = now;
  }

  if (buttonPressed != stableServiceButtonPressed &&
      static_cast<uint32_t>(now - lastRawButtonChangeMillis) >=
          kButtonDebounceMillis) {
    stableServiceButtonPressed = buttonPressed;
    if (stableServiceButtonPressed) {
      buttonPressedAtMillis = now;
      longPressHandled = false;
    } else if (!longPressHandled) {
      if (static_cast<uint32_t>(now - buttonPressedAtMillis) >=
          kWifiLongPressMillis) {
        Connectivity::instance().startFileServer();
        longPressHandled = true;
      } else {
        windowOpen = !windowOpen;
        manualWindowOverrideStartedMillis = now;
        manualWindowOverrideActive = true;
      }
    }
  }

  if (stableServiceButtonPressed && !longPressHandled &&
      static_cast<uint32_t>(now - buttonPressedAtMillis) >=
          kWifiLongPressMillis) {
    Connectivity::instance().startFileServer();
    longPressHandled = true;
  }
}

} // namespace

void setup() {
  setCpuFrequencyMhz(160);
  Serial.begin(921600);

#if (ENABLE_DEBUG_OUTPUT == 1)
  delay(3000);
  Serial.begin(921600);
  while (!Serial) {
    delay(100);
  }
#endif

  DEBUG_INFO(DIVIDER);
  DEBUG_INFO("Setup Air Quality Sensor [...]");
  DEBUG_INFO("Firmware version: %s", FIRMWARE_VERSION);
  DEBUG_INFO("Free heap: %u bytes", ESP.getFreeHeap());
  DEBUG_INFO("CPU frequency: %d MHz", getCpuFrequencyMhz());

  Wire.begin();

  if (!Display::instance().init()) {
    DEBUG_ERROR("SSD1306 display initialization failed!");
  }

  if (!DataStore::instance().init()) {
    DEBUG_ERROR("Failed to initialize DataStore!");
  }

  initializeServiceButton();

  if (!Connectivity::instance().init()) {
    DEBUG_ERROR("Failed to initialize connectivity!");
  }

  if (!sampler.init()) {
    DEBUG_ERROR("Failed to initialize sampler!");
  }

  serialCom.begin();

  DEBUG_INFO("Setup Air Quality Sensor [OK]");
}

void loop() {
  Connectivity::instance().run();
  sampler.run();
  serialCom.run();

  updateServiceButton(millis());

  const uint32_t now = millis();
  if (manualWindowOverrideActive &&
      static_cast<uint32_t>(now - manualWindowOverrideStartedMillis) >=
          kManualWindowOverrideDurationMillis) {
    manualWindowOverrideActive = false;
  }
  if (!manualWindowOverrideActive) {
    const uint32_t co2Ppm = sampler.getCo2Ppm();
    if (co2Ppm >= kWindowOpenCo2ThresholdPpm) {
      windowOpen = true;
    } else if (co2Ppm <= kWindowCloseCo2ThresholdPpm) {
      windowOpen = false;
    }
  }
  sampler.setWindowOpen(windowOpen);

  if (!hasDisplayedWindowState || windowOpen != displayedWindowOpen) {
    Display::instance().drawWindowOpen(windowOpen);
    displayedWindowOpen = windowOpen;
    hasDisplayedWindowState = true;
  }

  if (!hasWindowStateCommand || windowOpen != commandedWindowOpen) {
    if (windowOpen) {
      serialCom.sendOpenWindow();
    } else {
      serialCom.sendCloseWindow();
    }
    hasWindowStateCommand = true;
    commandedWindowOpen = windowOpen;
    lastWindowStateSendMillis = now;
  } else if (!serialCom.isConfirmed() &&
             static_cast<uint32_t>(now - lastWindowStateSendMillis) >=
                 kWindowStateFeedbackTimeoutMillis) {
    if (windowOpen) {
      serialCom.sendOpenWindow();
    } else {
      serialCom.sendCloseWindow();
    }
    lastWindowStateSendMillis = now;
  }
}
