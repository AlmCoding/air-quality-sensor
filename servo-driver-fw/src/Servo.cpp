#include "Servo.h"

#include <driver/ledc.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

Servo::Servo(uint8_t pin) : pin_(pin) {}

int32_t Servo::getAngle() const {
  return static_cast<int32_t>(std::lround(currentAngle_));
}

bool Servo::begin() {
  ledc_timer_config_t timerConfig = {};
  timerConfig.speed_mode = LEDC_LOW_SPEED_MODE;
  timerConfig.duty_resolution = LEDC_TIMER_14_BIT;
  timerConfig.timer_num = LEDC_TIMER_0;
  timerConfig.freq_hz = kPwmFrequencyHz;
  timerConfig.clk_cfg = LEDC_AUTO_CLK;
  if (ledc_timer_config(&timerConfig) != ESP_OK) {
    return false;
  }

  ledc_channel_config_t channelConfig = {};
  channelConfig.gpio_num = pin_;
  channelConfig.speed_mode = LEDC_LOW_SPEED_MODE;
  channelConfig.channel = LEDC_CHANNEL_0;
  channelConfig.intr_type = LEDC_INTR_DISABLE;
  channelConfig.timer_sel = LEDC_TIMER_0;
  channelConfig.duty = 0;
  channelConfig.hpoint = 0;
  if (ledc_channel_config(&channelConfig) != ESP_OK) {
    return false;
  }

  initialized_ = true;
  return writePulse(currentAngle_);
}

bool Servo::setAngle(float targetAngle, float maxSpeedDegreesPerSecond,
                     float accelerationDegreesPerSecondSquared) {
  if (!initialized_ || !std::isfinite(targetAngle) ||
      !std::isfinite(maxSpeedDegreesPerSecond) ||
      !std::isfinite(accelerationDegreesPerSecondSquared) ||
      maxSpeedDegreesPerSecond <= 0.0f ||
      accelerationDegreesPerSecondSquared <= 0.0f) {
    return false;
  }

  targetAngle = std::clamp(targetAngle, 0.0f, 180.0f);
  const float distance = std::fabs(targetAngle - currentAngle_);
  if (distance == 0.0f) {
    return true;
  }

  const float direction = targetAngle > currentAngle_ ? 1.0f : -1.0f;
  const float acceleration = accelerationDegreesPerSecondSquared;
  float peakSpeed = maxSpeedDegreesPerSecond;
  float accelerationTime = peakSpeed / acceleration;
  float accelerationDistance =
      0.5f * acceleration * accelerationTime * accelerationTime;
  float cruiseTime = 0.0f;

  if (2.0f * accelerationDistance > distance) {
    peakSpeed = std::sqrt(distance * acceleration);
    accelerationTime = peakSpeed / acceleration;
    accelerationDistance =
        0.5f * acceleration * accelerationTime * accelerationTime;
  } else {
    cruiseTime = (distance - 2.0f * accelerationDistance) / peakSpeed;
  }

  const float duration = 2.0f * accelerationTime + cruiseTime;
  if (!std::isfinite(duration)) {
    return false;
  }

  const uint32_t startTime = micros();
  float elapsed = 0.0f;

  while (elapsed < duration) {
    float traveled;
    if (elapsed < accelerationTime) {
      traveled = 0.5f * acceleration * elapsed * elapsed;
    } else if (elapsed < accelerationTime + cruiseTime) {
      traveled =
          accelerationDistance + peakSpeed * (elapsed - accelerationTime);
    } else {
      const float remaining = duration - elapsed;
      traveled = distance - 0.5f * acceleration * remaining * remaining;
    }

    if (!writePulse(currentAngle_ + direction * traveled)) {
      return false;
    }

    delay(kUpdateIntervalMs);
    elapsed = static_cast<uint32_t>(micros() - startTime) / 1000000.0f;
  }

  currentAngle_ = targetAngle;
  return writePulse(currentAngle_);
}

bool Servo::writePulse(float angle) {
  constexpr uint32_t minPulseUs = 500;
  constexpr uint32_t maxPulseUs = 2500;
  const uint32_t pulseWidthUs =
      minPulseUs + static_cast<uint32_t>(
                       std::lround((maxPulseUs - minPulseUs) * angle / 180.0f));
  const uint32_t duty = pulseWidthUs * kPwmDutySteps / kPwmPeriodUs;

  return ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty) == ESP_OK &&
         ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0) == ESP_OK;
}
