// SPDX-License-Identifier: GPL-3.0-or-later
// Host implementation of the Arduino functions. Time is simulated: delay()
// advances the clock without waiting.
#include <Arduino.h>
#include <SPI.h>
#include "stdlib_noniso.h"
#include "config.h"
#include "uc8179.h"

HostSerial Serial;
SPIClass SPI;

static uint64_t nowUs = 0;
static bool dataMode = true;
bool busyStuck = false; // for the tests: display missing, BUSY always active

extern "C"
{
void pinMode(uint8_t, uint8_t) {}

void digitalWrite(uint8_t pin, uint8_t value)
{
  if (pin == PIN_EPD_DC) dataMode = value;
  if (pin == PIN_EPD_RST && value == LOW) controller.reset();
}

int digitalRead(uint8_t pin)
{
  return pin == PIN_EPD_BUSY && (busyStuck || controller.busy()) ? LOW : HIGH;
}

uint16_t analogRead(uint8_t) { return 0; }
void delay(uint32_t ms) { nowUs += uint64_t(ms) * 1000; }
void delayMicroseconds(uint32_t us) { nowUs += us; }
// Each reading takes 1 us, so that loops waiting for a timeout can end.
unsigned long millis(void) { return ++nowUs / 1000; }
unsigned long micros(void) { return ++nowUs; }
void yield(void) {}

// Not in the Linux C library. ltoa() and ultoa() come from the Arduino core.
char *itoa(int value, char *text, int base) { return ltoa(value, text, base); }
char *utoa(unsigned value, char *text, int base) { return ultoa(value, text, base); }
}

uint8_t SPIClass::transfer(uint8_t value)
{
  if (dataMode) controller.data(value);
  else controller.command(value);
  return 0;
}
