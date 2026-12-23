/* Wi-Fi and NTP tests for ClimaInk Hardware Diagnostics.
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
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>

#include "config.h"
#include "tests.h"

// Written by the Wi-Fi event task, read by the tests.
static volatile uint8_t disconnectReason = 0; // 0: no disconnection seen
static volatile bool    associated       = false;

static void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info)
{
  if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED)
  {
    associated = true;
  }
  else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
  {
    associated = false;
    disconnectReason = info.wifi_sta_disconnected.reason;
  }
}

static void wifiOff()
{
  WiFi.disconnect();
  WiFi.mode(WIFI_OFF);
}

static bool credentialsConfigured()
{
  const String ssid = WIFI_SSID;
  // placeholders of config.cpp and secrets.h.example
  if (ssid.isEmpty() || ssid == "ssid" || ssid == "your-ssid")
  {
    Serial.println("Wi-Fi not configured: create platformio/include/secrets.h "
                   "and compile again.");
    return false;
  }
  return true;
}

// Explains why the connection failed, from the reason given by the Wi-Fi driver.
static void explainFailure()
{
  if (associated)
  {
    Serial.println("Connected to the access point, but no IP address received: "
                   "check the DHCP server of the router.");
    return;
  }
  const uint8_t reason = disconnectReason;
  if (reason == 0)
  {
    Serial.println("No answer from the Wi-Fi driver before the timeout.");
    return;
  }
  Serial.printf("Reason %d: %s\n", reason,
                WiFi.disconnectReasonName(
                  static_cast<wifi_err_reason_t>(reason)));
  switch (reason)
  {
    case WIFI_REASON_NO_AP_FOUND:
      Serial.println("Network not found, the password was not even tried.\n"
                     " - ESP32-S3 supports 2.4 GHz only: a 5 GHz network is "
                     "invisible to it.\n"
                     " - Check the name, including upper and lower case.\n"
                     " - Run the Wi-Fi scan to see the available networks.");
      break;
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      Serial.println("Network found, authentication failed: the password is "
                     "probably wrong. A weak signal can also cause this.");
      break;
    case WIFI_REASON_BEACON_TIMEOUT:
      Serial.println("Signal lost: move closer to the access point.");
      break;
    default:
      Serial.println("Network found, but the connection was refused or lost. "
                     "Check the router settings and the signal.");
  }
}

static bool connectWifi()
{
  static bool handlerRegistered = false;
  if (!handlerRegistered)
  {
    WiFi.onEvent(onWifiEvent);
    handlerRegistered = true;
  }
  associated = false;
  disconnectReason = 0;

  Serial.printf("Connecting to '%s'", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT)
  {
    Serial.print(".");
    delay(250);
  }
  Serial.println();
  if (WiFi.status() != WL_CONNECTED)
  {
    Serial.println("Connection failed.");
    explainFailure();
    return false;
  }
  const uint32_t elapsed = millis() - start;
  Serial.printf("Connected in %u ms, IP %s, RSSI %d dBm\n", elapsed,
                WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

Result testWifiScan(bool)
{
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  const int count = WiFi.scanNetworks();
  for (int i = 0; i < count; ++i)
  {
    Serial.printf("%4d dBm  ch %2d  %-8s  %s\n", WiFi.RSSI(i), WiFi.channel(i),
                  WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "open" : "secured",
                  WiFi.SSID(i).c_str());
  }
  WiFi.scanDelete();
  wifiOff();
  if (count < 0)
  {
    Serial.printf("Scan failed, error %d\n", count);
    return Result::FAIL;
  }
  Serial.printf("%d networks found (2.4 GHz only)\n", count);
  // The radio works, but with no network in range nothing has been received.
  return count > 0 ? Result::PASS : Result::CHECK;
}

Result testWifiConnect(bool)
{
  if (!credentialsConfigured())
  {
    return Result::SKIP;
  }
  const bool ok = connectWifi();
  wifiOff();
  return ok ? Result::PASS : Result::FAIL;
}

Result testNtp(bool)
{
  if (!credentialsConfigured())
  {
    return Result::SKIP;
  }
  if (!connectWifi())
  {
    wifiOff();
    return Result::FAIL;
  }

  // Forget earlier synchronizations, so that only a new one counts.
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);
  const uint32_t start = millis();
  bool synced = false;
  while (!synced && millis() - start < NTP_TIMEOUT)
  {
    // reading COMPLETED also resets the status, so read it once per iteration
    synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
    delay(100);
  }
  const uint32_t elapsed = millis() - start;
  sntp_stop();
  wifiOff();
  if (!synced)
  {
    Serial.printf("No answer from %s or %s\n", NTP_SERVER_1, NTP_SERVER_2);
    return Result::FAIL;
  }

  tm timeInfo = {};
  getLocalTime(&timeInfo);
  Serial.printf("Synchronized in %u ms\n", elapsed);
  Serial.println(&timeInfo, "Local time: %Y-%m-%d %H:%M:%S %Z");
  Serial.println("Compare it with a reliable clock.");
  return Result::PASS;
}
