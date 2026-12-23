/* CPU, memory and LED tests for ClimaInk Hardware Diagnostics.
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
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_system.h>

#include "console.h"
#include "tests.h"

static const uint32_t MB = 1024 * 1024;
static const uint32_t EXPECTED_FLASH = 16 * MB;
static const uint32_t EXPECTED_PSRAM = 8 * MB;

static const char *resetReasonName(esp_reset_reason_t reason)
{
  switch (reason)
  {
    case ESP_RST_POWERON:   return "power on";
    case ESP_RST_EXT:       return "external pin";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "PANIC (crash)";
    case ESP_RST_INT_WDT:   return "INTERRUPT WATCHDOG";
    case ESP_RST_TASK_WDT:  return "TASK WATCHDOG";
    case ESP_RST_WDT:       return "OTHER WATCHDOG";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake-up";
    case ESP_RST_BROWNOUT:  return "BROWNOUT (power supply too weak)";
    default:                return "unknown";
  }
}

Result testCpu(bool)
{
  // ESP.getChipRevision() returns only the major number. full_revision is
  // major * 100 + minor, the same data esptool prints as "v0.2".
  esp_chip_info_t chip = {};
  esp_chip_info(&chip);
  Serial.printf("Model        : %s, revision v%d.%d\n", ESP.getChipModel(),
                chip.full_revision / 100, chip.full_revision % 100);
  Serial.printf("Cores        : %d\n", ESP.getChipCores());
  Serial.printf("CPU frequency: %u MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("ESP-IDF      : %s\n", ESP.getSdkVersion());
  Serial.printf("Last reset   : %s\n", resetReasonName(esp_reset_reason()));
  return ESP.getChipCores() == 2 && ESP.getCpuFreqMHz() == 240
         ? Result::PASS : Result::FAIL;
}

Result testFlash(bool)
{
  uint32_t physicalSize = 0; // detected from the chip
  uint32_t headerSize   = 0; // declared by the firmware image
  if (esp_flash_get_physical_size(NULL, &physicalSize) != ESP_OK
   || esp_flash_get_size(NULL, &headerSize) != ESP_OK)
  {
    Serial.println("Cannot read the flash size.");
    return Result::FAIL;
  }
  Serial.printf("Detected size: %u MB\n", physicalSize / MB);
  Serial.printf("Image header : %u MB\n", headerSize / MB);

  const esp_partition_t *running = esp_ota_get_running_partition();
  uint32_t end = 0;
  Serial.println("Label            Type Sub  Offset     Size");
  esp_partition_iterator_t it = esp_partition_find(
    ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);
  while (it != NULL)
  {
    const esp_partition_t *p = esp_partition_get(it);
    Serial.printf("%-16s 0x%02x 0x%02x 0x%06x %6u KB%s\n", p->label, p->type,
                  p->subtype, p->address, p->size / 1024,
                  p == running ? "  <- running" : "");
    end = max(end, p->address + p->size);
    it = esp_partition_next(it);
  }
  Serial.printf("Partitions end at 0x%06x\n", end);

  return physicalSize == EXPECTED_FLASH && headerSize == EXPECTED_FLASH
         && end != 0 && end <= physicalSize ? Result::PASS : Result::FAIL;
}

// Writes a pattern derived from the position, then reads it back. Returns the
// number of wrong words.
static uint32_t checkMemory(volatile uint32_t *mem, size_t words, uint32_t mask)
{
  for (size_t i = 0; i < words; ++i)
  {
    mem[i] = (i * 2654435761u) ^ mask;
  }
  uint32_t errors = 0;
  for (size_t i = 0; i < words; ++i)
  {
    if (mem[i] != ((i * 2654435761u) ^ mask))
    {
      ++errors;
    }
  }
  return errors;
}

Result testPsram(bool)
{
  if (!psramFound())
  {
    Serial.println("PSRAM not initialized. Check memory_type (qio_opi) and the "
                   "module marking (N16R8).");
    return Result::FAIL;
  }
  Serial.printf("Size         : %u bytes\n", ESP.getPsramSize());
  Serial.printf("Free         : %u bytes\n", ESP.getFreePsram());

  // Largest free block, so nearly the whole chip is tested.
  const size_t size = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)
                      & ~static_cast<size_t>(3);
  uint32_t *mem = static_cast<uint32_t *>(
    heap_caps_malloc(size, MALLOC_CAP_SPIRAM));
  if (mem == NULL)
  {
    Serial.printf("Cannot allocate %u bytes.\n", size);
    return Result::FAIL;
  }
  Serial.printf("Testing      : %u bytes\n", size);
  const uint32_t errors = checkMemory(mem, size / 4, 0)
                        + checkMemory(mem, size / 4, 0xFFFFFFFF);
  heap_caps_free(mem);
  Serial.printf("Wrong words  : %u\n", errors);

  // The heap allocator reserves a small part of the 8 MB.
  return errors == 0 && ESP.getPsramSize() > EXPECTED_PSRAM - MB / 4
         ? Result::PASS : Result::FAIL;
}

static void printHeap()
{
  Serial.printf("internal: free %6u, minimum %6u, largest block %6u | "
                "PSRAM: free %7u, minimum %7u\n",
                ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(),
                ESP.getFreePsram(), ESP.getMinFreePsram());
}

Result testHeap(bool interactive)
{
  printHeap();
  if (interactive)
  {
    Serial.println("Updating every second, press any key to stop.");
    flushInput();
    uint32_t last = millis();
    while (!Serial.available())
    {
      if (millis() - last >= 1000)
      {
        last += 1000;
        printHeap();
      }
      delay(10);
    }
    flushInput();
  }
  const bool ok = heap_caps_check_integrity_all(true);
  Serial.printf("Heap integrity: %s\n", ok ? "ok" : "CORRUPTED");
  return ok ? Result::PASS : Result::FAIL;
}

Result testRgbLed(bool interactive)
{
  static const uint8_t LEVEL = 32; // of 255, bright enough and not dazzling
  Serial.println("Expected sequence: red, green, blue, off.");
  neopixelWrite(RGB_BUILTIN, LEVEL, 0, 0);
  delay(700);
  neopixelWrite(RGB_BUILTIN, 0, LEVEL, 0);
  delay(700);
  neopixelWrite(RGB_BUILTIN, 0, 0, LEVEL);
  delay(700);
  neopixelWrite(RGB_BUILTIN, 0, 0, 0);
  if (!interactive)
  {
    return Result::CHECK;
  }
  return askYesNo("Did you see the expected sequence?") ? Result::PASS
                                                        : Result::FAIL;
}
