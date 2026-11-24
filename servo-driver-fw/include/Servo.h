#pragma once

#include <Arduino.h>

class Servo {
public:
  explicit Servo(uint8_t pin);
  bool begin();
  int32_t getAngle() const;
  bool setAngle(float targetAngle, float maxSpeedDegreesPerSecond,
                float accelerationDegreesPerSecondSquared);

private:
  static constexpr uint32_t kPwmFrequencyHz = 50;
  static constexpr uint32_t kPwmPeriodUs = 20000;
  static constexpr uint32_t kPwmDutySteps = 16384;
  static constexpr uint32_t kUpdateIntervalMs = 20;

  bool writePulse(float angle);

  uint8_t pin_;
  float currentAngle_ = 0.0f;
  bool initialized_ = false;
};
