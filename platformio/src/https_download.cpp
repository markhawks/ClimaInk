// SPDX-License-Identifier: GPL-3.0-or-later
#include "https_download.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <algorithm>
#include <ctime>
#include "config.h"

namespace climaink
{

namespace
{
constexpr int64_t VALID_TIME = 1767225600; // 1 January 2026: before it the clock is not set
constexpr uint32_t ANSWER_MS = 20000;      // for the whole answer
constexpr size_t MAXIMUM_BYTES = 64 * 1024;
constexpr int ATTEMPTS = 3;
constexpr uint32_t WAIT_MS[ATTEMPTS - 1] = {2000, 10000};

// The answer, with a limit of size and of total time: the limit of the library restarts at
// every byte. The buffer avoids one TLS call for each character.
class Answer : public Stream
{
public:
  explicit Answer(WiFiClient &client) : client(client) {}
  int available() override { return size - position + client.available(); }
  int peek() override { return fill() ? buffer[position] : -1; }
  int read() override { return fill() ? buffer[position++] : -1; }
  size_t readBytes(char *target, size_t length) override
  {
    size_t count = 0;
    for (int c; count < length && (c = read()) >= 0; ++count) target[count] = c;
    return count;
  }
  size_t write(uint8_t) override { return 0; }
  void flush() override {}

  size_t bytes = 0;
  bool expired = false;

private:
  bool fill()
  {
    if (position < size) return true;
    if (bytes >= MAXIMUM_BYTES) return false;
    while (!client.available())
    {
      // Closed by the server: with HTTP/1.0 it is the normal end.
      if (!client.connected() && !client.available()) return false;
      expired = millis() - start > ANSWER_MS;
      if (expired) return false;
      delay(5);
    }
    position = 0;
    size = std::max(0, client.read(buffer, sizeof(buffer)));
    if (!size) return false;
    bytes += size;
    return true;
  }

  WiFiClient &client;
  uint8_t buffer[512];
  int position = 0, size = 0;
  const uint32_t start = millis();
};

FetchStatus statusOf(int http)
{
  if (http == HTTPC_ERROR_READ_TIMEOUT) return FetchStatus::Timeout;
  if (http <= 0) return FetchStatus::NoNetwork;
  if (http == 401 || http == 403) return FetchStatus::Unauthorized;
  if (http == 429) return FetchStatus::LimitReached;
  if (http >= 500) return FetchStatus::ServerError;
  return FetchStatus::BadRequest;
}

FetchStatus attempt(const char *host, const String &path, const char *authorities,
                    const std::function<FetchStatus(Stream &)> &parse, DownloadReport &report)
{
  WiFiClientSecure client;
  client.setCACert(authorities);
  client.setHandshakeTimeout(HTTP_CLIENT_TCP_TIMEOUT / 1000);
  HTTPClient http;
  http.setConnectTimeout(HTTP_CLIENT_TCP_TIMEOUT);
  http.setTimeout(HTTP_CLIENT_TCP_TIMEOUT);
  // With HTTP/1.1 the answer is chunked, and the stream would contain the chunk sizes.
  http.useHTTP10(true);
  const char *COST = "X-RateLimit-Cost";
  http.collectHeaders(&COST, 1);
  FetchStatus status = FetchStatus::NoNetwork;
  if (http.begin(client, host, 443, path, true))
  {
    report.httpStatus = http.GET();
    report.cost = http.header(COST);
    status = statusOf(report.httpStatus);
    if (report.httpStatus == HTTP_CODE_OK)
    {
      Answer answer(client);
      status = parse(answer);
      report.bytes = answer.bytes;
      if (status != FetchStatus::Ok && answer.expired) status = FetchStatus::Timeout;
    }
  }
  http.end();
  client.stop();
  return status;
}
}

FetchStatus httpsDownload(const char *host, const String &path, const char *authorities,
                          const std::function<FetchStatus(Stream &)> &parse,
                          DownloadReport &report)
{
  report = {};
  if (time(nullptr) < VALID_TIME) return FetchStatus::NoNetwork;
  while (true)
  {
    if (WiFi.status() != WL_CONNECTED) return FetchStatus::NoNetwork;
    const uint32_t start = millis();
    const FetchStatus status = attempt(host, path, authorities, parse, report);
    report.milliseconds = millis() - start;
    ++report.attempts;
    const bool network = status == FetchStatus::NoNetwork ||
                         status == FetchStatus::Timeout || status == FetchStatus::ServerError;
    const int limit = network ? ATTEMPTS : status == FetchStatus::Incomplete ? 2 : 1;
    if (report.attempts >= limit) return status;
    delay(WAIT_MS[report.attempts - 1]);
  }
}

}
