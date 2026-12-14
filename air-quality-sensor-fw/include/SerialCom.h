#pragma once

#include <Arduino.h>

class SerialCom {
public:
  void begin();
  void run();
  void sendOpenWindow();
  void sendCloseWindow();
  bool isConfirmed() const;

private:
  static constexpr uint32_t kConfirmationTimeoutMillis = 690;
  static constexpr uint32_t kBaudRate = 115200;
  static constexpr uint8_t kRxPin = 20;
  static constexpr uint8_t kTxPin = 21;
  static constexpr uint8_t kRePin = 10;

  void sendCommand(const char *command);
  void processResponseByte(uint8_t responseByte);

  const char *pendingCommand_ = nullptr;
  uint32_t lastCommandMillis_ = 0;
  char responseLine_[3] = {};
  size_t responseLength_ = 0;
  bool responseOverflowed_ = false;
  bool waitingForConfirmation_ = false;
  bool confirmed_ = false;
};
