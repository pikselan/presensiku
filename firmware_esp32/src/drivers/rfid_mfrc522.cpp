// =====================================================================
//  rfid_mfrc522.cpp
// =====================================================================
#include "drivers/rfid_mfrc522.h"

#include <SPI.h>
#include <Arduino.h>

#include "config.h"

namespace psk {

bool RfidMfrc522::begin() {
  // Explicit SPI pins keep the wiring identical to the schematic even on
  // boards where the default VSPI pins differ.
  SPI.begin(RFID_SPI_SCK, RFID_SPI_MISO, RFID_SPI_MOSI, SS_PIN);
  mfrc522_.PCD_Init();
  delay(5);  // datasheet: > 50 ms after power-up; boot already took longer

  // A version register of 0x00/0xFF means the reader is not responding.
  const uint8_t version = mfrc522_.PCD_ReadRegister(MFRC522::VersionReg);
  initialized_ = (version != 0x00 && version != 0xFF);
  if (!initialized_) {
    mfrc522_.PCD_Reset();
  }
  cardLatched_ = false;
  return initialized_;
}

bool RfidMfrc522::pollUid(uint32_t nowMs, Uid &out) {
  if (!initialized_) return false;

  // Throttle bus traffic: the state machine already polls at 250 ms, but
  // this guards against a caller polling in a tight loop.
  if ((uint32_t)(nowMs - lastPollMs_) < RFID_READ_INTERVAL_MS) return false;
  lastPollMs_ = nowMs;

  if (cardLatched_) return false;  // same card still attached

  if (!mfrc522_.PICC_IsNewCardPresent()) return false;
  if (!mfrc522_.PICC_ReadCardSerial()) return false;

  out.size = mfrc522_.uid.size > RFID_UID_MAX_LEN
                 ? RFID_UID_MAX_LEN
                 : mfrc522_.uid.size;
  for (uint8_t i = 0; i < out.size; ++i) {
    out.bytes[i] = mfrc522_.uid.uidByte[i];
  }

  // Latch: no further reads until releaseCard() (after the transaction)
  // or until the card is physically removed.
  cardLatched_ = true;
  mfrc522_.PICC_HaltA();
  return true;
}

void RfidMfrc522::releaseCard() {
  cardLatched_ = false;
}

}  // namespace psk
