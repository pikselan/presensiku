// =====================================================================
//  test/platform_check/shim/Arduino.h
// =====================================================================
//  Host-side *type check* shim for the Arduino-ESP32 API surface used by
//  the platform layer. It lets CI run
//      g++ -fsyntax-only
//  over src/platform/esp32/* and src/drivers/* without the real 200 MB
//  toolchain. It mirrors the upstream signatures closely enough to catch
//  API drift, but it does NOT emulate behaviour - never link tests
//  against it.
// =====================================================================
#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------
//  Core types / constants
// ---------------------------------------------------------------------
class String;

struct IPAddress {
  IPAddress();
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
  String toString() const;
  bool operator==(const IPAddress &other) const;
  operator uint32_t() const;
};

class String {
 public:
  String();
  String(const char *);
  String(const String &);
  ~String();
  String &operator=(const char *);
  bool operator==(const char *) const;
  bool operator!=(const char *) const;
  char operator[](unsigned int) const;
  unsigned int length() const;
  const char *c_str() const;
  String &operator+=(const char *);
  String &operator+=(const String &);
  void trim();
  void reserve(unsigned int size);
  bool isEmpty() const;
  const char *begin() const;
  const char *end() const;
  String operator+(const String &) const;
  String operator+(const char *) const;

 private:
  char buffer[192];
};

enum Print { };
extern const char *PROGMEM_STR;

#define PROGMEM
#define FPSTR(x) (reinterpret_cast<const char *>(x))
#ifndef F
#define F(x) (x)
#endif

// ---------------------------------------------------------------------
//  Time / GPIO / PWM (LEDC)
// ---------------------------------------------------------------------
unsigned long millis();
unsigned long micros();
void delay(unsigned long ms);

enum PinMode { INPUT = 0x01, OUTPUT = 0x03, INPUT_PULLUP = 0x05 };
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
constexpr uint8_t HIGH = 1;
constexpr uint8_t LOW = 0;

bool ledcAttach(uint8_t pin, uint32_t freq, uint8_t resolution);
bool ledcWrite(uint8_t pin, uint32_t duty);
void ledcSetup(uint8_t channel, uint32_t freq, uint8_t resolution);
void ledcAttachPin(uint8_t pin, uint8_t channel);
void ledcWriteChannel(uint8_t channel, uint32_t duty);
void ledcDetach(uint8_t pin);

// ---------------------------------------------------------------------
//  Serial
// ---------------------------------------------------------------------
class HardwareSerial {
 public:
  void begin(unsigned long baud);
  void println(const char *s = "");
  void println(const String &s);
  void printf(const char *fmt, ...);
  size_t write(uint8_t);
};

extern HardwareSerial Serial;

// ---------------------------------------------------------------------
//  ESP system helpers
// ---------------------------------------------------------------------
class EspClass {
 public:
  uint64_t getEfuseMac() const;
  uint32_t getFreeHeap() const;
  const char *getChipModel() const;
  uint32_t getCpuFreqMHz() const;
};
extern EspClass ESP;

void esp_restart();
uint32_t esp_random();

// task watchdog
typedef struct {
  uint32_t timeout_ms;
  uint32_t idle_core_mask;
  bool trigger_panic;
} esp_task_wdt_config_t;

bool esp_task_wdt_init(uint32_t timeout, bool panic);
bool esp_task_wdt_init(esp_task_wdt_config_t *config);
bool esp_task_wdt_add(void *handle);
bool esp_task_wdt_reset();

// NVS / time - use the host <time.h> so the shim never conflicts with
// the C library declarations.
#include <time.h>
void configTzTime(const char *tz, const char *server1, const char *server2 = nullptr,
                  const char *server3 = nullptr);

// Version macros normally supplied by the core.
#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 3
#endif
