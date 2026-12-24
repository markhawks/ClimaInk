// SPDX-License-Identifier: GPL-3.0-or-later
// SPI bus connected to the simulated display controller.
#pragma once
#include <Arduino.h>

#define SPI_MODE0 0

struct SPISettings
{
  SPISettings(uint32_t = 0, uint8_t = 0, uint8_t = 0) {}
};

class SPIClass
{
public:
  void begin(int8_t = -1, int8_t = -1, int8_t = -1, int8_t = -1) {}
  void end() {}
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t data);
};
extern SPIClass SPI;
