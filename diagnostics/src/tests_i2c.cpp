/* I2C and BME280 tests for ClimaInk Hardware Diagnostics.
 * Copyright (C) 2026  ClimaInk contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <Arduino.h>
#include <Adafruit_BME280.h>
#include <Wire.h>

#include "config.h"
#include "tests.h"

static const uint8_t REG_CHIP_ID = 0xD0;

// Powers the sensor and starts the bus. Returns false if a line is stuck low:
// scanning would then be slow and meaningless.
static bool startBus()
{
  pinMode(PIN_BME_PWR, OUTPUT);
  digitalWrite(PIN_BME_PWR, HIGH);
  pinMode(PIN_BME_SDA, INPUT_PULLUP);
  pinMode(PIN_BME_SCL, INPUT_PULLUP);
  delay(300); // sensor start-up
  const bool sda = digitalRead(PIN_BME_SDA);
  const bool scl = digitalRead(PIN_BME_SCL);
  Serial.printf("SDA GPIO%d: %s, SCL GPIO%d: %s\n",
                PIN_BME_SDA, sda ? "high" : "LOW",
                PIN_BME_SCL, scl ? "high" : "LOW");
  if (!sda || !scl)
  {
    Serial.println("Bus line stuck low: check for shorts and swapped wires.");
    return false;
  }
  return Wire.begin(PIN_BME_SDA, PIN_BME_SCL, 100000);
}

static void stopBus()
{
  Wire.end();
  digitalWrite(PIN_BME_PWR, LOW);
}

static bool devicePresent(uint8_t address)
{
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

static int readChipId(uint8_t address)
{
  Wire.beginTransmission(address);
  Wire.write(REG_CHIP_ID);
  if (Wire.endTransmission() != 0
   || Wire.requestFrom(address, static_cast<uint8_t>(1)) != 1)
  {
    return -1;
  }
  return Wire.read();
}

Result testI2cScan(bool)
{
  if (!startBus())
  {
    stopBus();
    return Result::FAIL;
  }
  int found = 0;
  for (uint8_t address = 0x08; address <= 0x77; ++address)
  {
    if (devicePresent(address))
    {
      Serial.printf("Device at 0x%02X\n", address);
      ++found;
    }
  }
  stopBus();
  Serial.printf("%d devices found\n", found);
  return found > 0 ? Result::PASS : Result::SKIP;
}

static Result readBme280(uint8_t address)
{
  Adafruit_BME280 bme;
  if (!bme.begin(address, &Wire))
  {
    Serial.println("The sensor does not initialize.");
    return Result::FAIL;
  }
  const float temperature = bme.readTemperature();
  const float humidity    = bme.readHumidity();
  const float pressure    = bme.readPressure() / 100.0f;
  Serial.printf("Temperature: %.2f C\nHumidity   : %.1f %%\n"
                "Pressure   : %.1f hPa (not reduced to sea level)\n",
                temperature, humidity, pressure);
  // Indoor plausibility limits. NAN fails every comparison.
  const bool plausible = temperature > -10 && temperature < 50
                      && humidity > 1 && humidity < 100
                      && pressure > 700 && pressure < 1100;
  if (!plausible)
  {
    Serial.println("Values outside the plausible indoor range.");
  }
  return plausible ? Result::PASS : Result::FAIL;
}

Result testBme280(bool)
{
  if (!startBus())
  {
    stopBus();
    return Result::FAIL;
  }

  Result result = Result::SKIP;
  bool found = false;
  for (uint8_t address = 0x76; address <= 0x77 && !found; ++address)
  {
    if (!devicePresent(address))
    {
      continue;
    }
    found = true;
    const int id = readChipId(address);
    Serial.printf("Address 0x%02X, chip ID 0x%02X\n", address, id & 0xFF);
    switch (id)
    {
      case 0x60:
        Serial.println("BME280 identified");
        result = readBme280(address);
        if (address != BME_ADDRESS)
        {
          Serial.printf("The firmware expects 0x%02X: update BME_ADDRESS or the "
                        "SDO wiring.\n", BME_ADDRESS);
          result = Result::FAIL;
        }
        break;
      case 0x56:
      case 0x57:
      case 0x58:
        Serial.println("This is a BMP280: it does not measure humidity.");
        result = Result::FAIL;
        break;
      case 0x61:
        Serial.println("This is a BME680: select SENSOR_BME680 in config.h.");
        result = Result::FAIL;
        break;
      default:
        Serial.println("Unknown device or read error.");
        result = Result::FAIL;
    }
  }
  if (!found)
  {
    Serial.println("No sensor at 0x76 or 0x77.");
  }
  stopBus();
  return result;
}
