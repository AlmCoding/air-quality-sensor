#include "SerialCom.h"

void SerialCom::begin() {
  pinMode(kRePin, OUTPUT);
  digitalWrite(kRePin, LOW);
  Serial1.begin(kBaudRate, SERIAL_8N1, kRxPin, kTxPin);
}

void SerialCom::run() {
  while (Serial1.available() > 0) {
    const int responseByte = Serial1.read();
    if (responseByte >= 0) {
      const auto receivedByte = static_cast<uint8_t>(responseByte);
      Serial.write(receivedByte);
      processResponseByte(receivedByte);
    }
  }

  if (waitingForConfirmation_ &&
      static_cast<uint32_t>(millis() - lastCommandMillis_) >=
          kConfirmationTimeoutMillis) {
    digitalWrite(kRePin, HIGH);
    delayMicroseconds(1);
    Serial1.print(pendingCommand_);
    Serial1.flush();
    digitalWrite(kRePin, LOW);
    lastCommandMillis_ = millis();
  }
}

void SerialCom::sendOpenWindow() { sendCommand("set 180\n"); }

void SerialCom::sendCloseWindow() { sendCommand("set 0\n"); }

bool SerialCom::isConfirmed() const { return confirmed_; }

void SerialCom::sendCommand(const char *command) {
  pendingCommand_ = command;
  waitingForConfirmation_ = true;
  confirmed_ = false;
  digitalWrite(kRePin, HIGH);
  delayMicroseconds(1);
  Serial1.print(pendingCommand_);
  Serial1.flush();
  digitalWrite(kRePin, LOW);
  lastCommandMillis_ = millis();
}

void SerialCom::processResponseByte(uint8_t responseByte) {
  if (responseByte == '\n') {
    if (!responseOverflowed_ && responseLength_ == 2 &&
        responseLine_[0] == 'o' && responseLine_[1] == 'k') {
      confirmed_ = true;
      waitingForConfirmation_ = false;
    }
    responseLength_ = 0;
    responseOverflowed_ = false;
    return;
  }

  if (responseLength_ < sizeof(responseLine_)) {
    responseLine_[responseLength_++] = static_cast<char>(responseByte);
  } else {
    responseOverflowed_ = true;
  }
}
