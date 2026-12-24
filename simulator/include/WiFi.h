// SPDX-License-Identifier: GPL-3.0-or-later
// The API client is replaced by a file: the firmware JSON parser is unchanged.
#pragma once
#include <Arduino.h>

typedef enum
{
  WL_NO_SHIELD = 255,
  WL_IDLE_STATUS = 0,
  WL_NO_SSID_AVAIL = 1,
  WL_SCAN_COMPLETED = 2,
  WL_CONNECTED = 3,
  WL_CONNECT_FAILED = 4,
  WL_CONNECTION_LOST = 5,
  WL_DISCONNECTED = 6
} wl_status_t;

class WiFiClient : public Stream
{
public:
  explicit WiFiClient(const char *path) : file(fopen(path, "rb")) {}
  WiFiClient(const WiFiClient &) = delete;
  WiFiClient &operator=(const WiFiClient &) = delete;
  ~WiFiClient() { if (file) fclose(file); }
  bool isOpen() const { return file != nullptr; }
  size_t write(uint8_t) override { return 0; }
  int available() override { return peek() < 0 ? 0 : 1; }
  int read() override { return file ? fgetc(file) : -1; }
  int peek() override
  {
    if (!file) return -1;
    int c = fgetc(file);
    if (c != EOF) ungetc(c, file);
    return c;
  }
  void flush() override {}

private:
  FILE *file;
};
