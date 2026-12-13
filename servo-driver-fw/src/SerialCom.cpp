#include "SerialCom.h"

#include "Servo.h"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>

#ifndef ENABLE_RS485_HEARTBEAT
#define ENABLE_RS485_HEARTBEAT 0
#endif

namespace {
#if ENABLE_RS485_HEARTBEAT
constexpr uint32_t kHeartbeatIntervalMs = 3000;
#endif
} // namespace

SerialCom::SerialCom(Servo &servo, float maxSpeedDegreesPerSecond,
                     float accelerationDegreesPerSecondSquared,
                     uint32_t rs485BaudRate)
    : servo_(servo), maxSpeedDegreesPerSecond_(maxSpeedDegreesPerSecond),
      accelerationDegreesPerSecondSquared_(
          accelerationDegreesPerSecondSquared),
      rs485BaudRate_(rs485BaudRate) {}

void SerialCom::begin() {
  pinMode(MODBUS_RE_PIN, OUTPUT);
  digitalWrite(MODBUS_RE_PIN, LOW);
  Serial1.begin(rs485BaudRate_, SERIAL_8N1, MODBUS_RX_PIN, MODBUS_TX_PIN);
#if ENABLE_RS485_HEARTBEAT
  lastHeartbeatMs_ = millis();
#endif
}

bool SerialCom::run() {
#if ENABLE_RS485_HEARTBEAT
  const uint32_t now = millis();
  if (now - lastHeartbeatMs_ >= kHeartbeatIntervalMs) {
    respond(Serial1, "alive\n", true);
    lastHeartbeatMs_ = now;
  }
#endif

  return processPort(Serial, Serial, usbBuffer_, false) &&
         processPort(Serial1, Serial1, rs485Buffer_, true);
}

bool SerialCom::processPort(Stream &input, Print &output, CommandBuffer &buffer,
                            bool isRs485) {
  while (input.available() > 0) {
    const int nextByte = input.read();
    if (nextByte < 0) {
      break;
    }

    if (nextByte == '\n') {
      if (buffer.overflowed) {
        respond(output, "ERROR\n", isRs485);
      } else {
        buffer.data[buffer.length] = '\0';
        if (!processLine(buffer.data, output, isRs485)) {
          buffer.length = 0;
          buffer.overflowed = false;
          return false;
        }
      }

      buffer.length = 0;
      buffer.overflowed = false;
    } else if (nextByte == '\0') {
      buffer.overflowed = true;
    } else if (!buffer.overflowed) {
      if (buffer.length < sizeof(buffer.data) - 1) {
        buffer.data[buffer.length++] = static_cast<char>(nextByte);
      } else {
        buffer.overflowed = true;
      }
    }
  }

  return true;
}

bool SerialCom::processLine(const char *line, Print &output, bool isRs485) {
  while (std::isspace(static_cast<unsigned char>(*line))) {
    ++line;
  }

  const char *lineEnd = line + std::strlen(line);
  while (lineEnd > line &&
         std::isspace(static_cast<unsigned char>(lineEnd[-1]))) {
    --lineEnd;
  }

  if (lineEnd - line == 3 && std::strncmp(line, "get", 3) == 0) {
    if (isRs485) {
      digitalWrite(MODBUS_RE_PIN, HIGH);
      delayMicroseconds(1);
    }
    output.print("angle ");
    output.print(servo_.getAngle());
    output.write('\n');
    output.flush();
    if (isRs485) {
      digitalWrite(MODBUS_RE_PIN, LOW);
    }
    return true;
  }

  if (std::strncmp(line, "set ", 4) != 0) {
    respond(output, "ERROR\n", isRs485);
    return true;
  }

  const char *value = line + 4;
  if (*value == '\0') {
    respond(output, "ERROR\n", isRs485);
    return true;
  }

  errno = 0;
  char *end = nullptr;
  const long angle = std::strtol(value, &end, 10);
  if (end == value) {
    respond(output, "ERROR\n", isRs485);
    return true;
  }

  while (end != nullptr && std::isspace(static_cast<unsigned char>(*end))) {
    ++end;
  }

  if (end == nullptr || *end != '\0' || errno == ERANGE || angle < 0 ||
      angle > 180) {
    respond(output, "ERROR\n", isRs485);
    return true;
  }

  respond(output, "OK\n", isRs485);
  return servo_.setAngle(static_cast<float>(angle), maxSpeedDegreesPerSecond_,
                         accelerationDegreesPerSecondSquared_);
}

void SerialCom::respond(Print &output, const char *response, bool isRs485) {
  if (isRs485) {
    digitalWrite(MODBUS_RE_PIN, HIGH);
    delayMicroseconds(1);
  }
  output.print(response);
  output.flush();
  if (isRs485) {
    digitalWrite(MODBUS_RE_PIN, LOW);
  }
}
