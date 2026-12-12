// =====================================================================
//  test/platform_check/shim/libs/MFRC522.h - signature-only shim
// =====================================================================
#pragma once

#include "../Arduino.h"
#include "../SPI.h"

class MFRC522 {
 public:
  typedef uint8_t byte;
  struct Uid {
    byte size;
    byte uidByte[10];
    byte sak;
  };
  enum PCD_Register { VersionReg = 0x37 };
  enum StatusCode { STATUS_OK = 0 };

  explicit MFRC522(byte chipSelectPin, byte resetPowerDownPin);
  void PCD_Init();
  void PCD_Reset();
  byte PCD_ReadRegister(PCD_Register reg);
  bool PICC_IsNewCardPresent();
  bool PICC_ReadCardSerial();
  void PICC_HaltA();

  Uid uid;
};
