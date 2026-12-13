#pragma once

#include <Arduino.h>

class Servo;

class SerialCom {
public:
  SerialCom(Servo &servo, float maxSpeedDegreesPerSecond,
            float accelerationDegreesPerSecondSquared,
            uint32_t rs485BaudRate);

  void begin();
  bool run();

private:
  static constexpr uint8_t MODBUS_RX_PIN = 20;
  static constexpr uint8_t MODBUS_TX_PIN = 21;
  static constexpr uint8_t MODBUS_RE_PIN = 10;
  static constexpr size_t kMaxCommandLength = 32;

  struct CommandBuffer {
    char data[kMaxCommandLength];
    size_t length = 0;
    bool overflowed = false;
  };

  bool processPort(Stream &input, Print &output, CommandBuffer &buffer,
                   bool isRs485);
  bool processLine(const char *line, Print &output, bool isRs485);
  void respond(Print &output, const char *response, bool isRs485);

  Servo &servo_;
  float maxSpeedDegreesPerSecond_;
  float accelerationDegreesPerSecondSquared_;
  uint32_t rs485BaudRate_;
  uint32_t lastHeartbeatMs_ = 0;
  CommandBuffer usbBuffer_;
  CommandBuffer rs485Buffer_;
};
