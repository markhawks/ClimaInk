// SPDX-License-Identifier: GPL-3.0-or-later
// Minimal host replacement for the ESP32 Arduino core. String, Print and Stream
// are the real ones, compiled from the installed Arduino core.
//
// The include guard is the one used by the core on purpose: this file is force
// included first, so the original Arduino.h becomes empty.
#ifndef Arduino_h
#define Arduino_h

// Same method for the hardware headers included by the core sources.
#define HAL_ESP32_HAL_H_
#define __ARDUHAL_LOG_H__

#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pgmspace.h>

typedef uint8_t byte;
typedef bool boolean;

#define LOW 0
#define HIGH 1
#define INPUT 0x01
#define OUTPUT 0x03
#define INPUT_PULLUP 0x05
#define DEC 10
#define HEX 16
#define OCT 8
#define BIN 2
#define MSBFIRST 1
#define LSBFIRST 0
#define IRAM_ATTR
#define radians(deg) ((deg) * 0.017453292519943295)
#define log_e(...)
#define log_w(...)
#define log_d(...)

// As on the Freenove board: the RGB LED has a virtual pin number.
#define RGB_BUILTIN 97
#define LED_BUILTIN 97

#ifdef __cplusplus
extern "C" {
#endif
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
uint16_t analogRead(uint8_t pin);
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
unsigned long millis(void);
unsigned long micros(void);
void yield(void);
#ifdef __cplusplus
}

#include <algorithm>
#include <cmath>
#include "WString.h"

inline char toUpperCase(int c) { return toupper(c); }
inline char toLowerCase(int c) { return tolower(c); }
#include "Stream.h"

using std::isinf;
using std::isnan;
using std::max;
using std::min;

// Serial output goes to stderr.
class HostSerial : public Stream
{
public:
  bool enabled = true;
  void begin(unsigned long) {}
  size_t write(uint8_t c) override
  {
    return !enabled || fputc(c, stderr) != EOF ? 1 : 0;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};
extern HostSerial Serial;
#endif

#endif
