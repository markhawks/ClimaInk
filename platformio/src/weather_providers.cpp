// SPDX-License-Identifier: GPL-3.0-or-later
#include "weather_providers.h"
#include <WiFiClientSecure.h>
#include <ctime>
#include <memory>
#include <new>
#include "cert.h"
#include "client_utils.h"
#include "config.h"
#include "open_meteo.h"

namespace climaink
{

// ISRG Root X1 (until 2035) and X2 (until 2040), from letsencrypt.org/certificates.
static const char ISRG_ROOTS[] = R"CERT(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)CERT";

OpenMeteo::OpenMeteo(const char *authorities)
    : authorities(authorities ? authorities : ISRG_ROOTS)
{
}

FetchStatus OpenMeteo::fetchForecast(Forecast &result)
{
  return httpsDownload("api.open-meteo.com", openMeteoForecastPath(LAT, LON), authorities,
                       [&](Stream &json) {
                         return parseOpenMeteoForecast(json, time(nullptr), result);
                       },
                       report);
}

FetchStatus OpenMeteo::fetchAir(AirData &result)
{
  return httpsDownload("air-quality-api.open-meteo.com", openMeteoAirPath(LAT, LON),
                       authorities,
                       [&](Stream &json) {
                         return parseOpenMeteoAir(json, time(nullptr), result);
                       },
                       report);
}

#ifndef USE_HTTP
// Codes of client_utils.cpp: -256 and below for the parser, -512 and below for the Wi-Fi.
static FetchStatus statusOf(int code)
{
  if (code == HTTP_CODE_OK) return FetchStatus::Ok;
  if (code <= -512) return FetchStatus::NoNetwork;
  if (code <= -256) return FetchStatus::Incomplete;
  if (code == HTTPC_ERROR_READ_TIMEOUT) return FetchStatus::Timeout;
  if (code <= 0) return FetchStatus::NoNetwork;
  if (code == 401 || code == 403) return FetchStatus::Unauthorized;
  if (code == 429) return FetchStatus::LimitReached;
  return code >= 500 ? FetchStatus::ServerError : FetchStatus::BadRequest;
}

FetchStatus OpenWeatherMap::fetchForecast(Forecast &result)
{
  WiFiClientSecure client;
  client.setCACert(cert_Sectigo_Public_Server_Authentication_Root_R46);
  const std::unique_ptr<owm_resp_onecall_t> answer(new (std::nothrow) owm_resp_onecall_t());
  const std::unique_ptr<Forecast> next(new (std::nothrow) Forecast);
  if (!answer || !next) return FetchStatus::Incomplete;
  httpStatus = getOWMonecall(client, *answer);
  const FetchStatus status = statusOf(httpStatus);
  if (status != FetchStatus::Ok) return status;
  fromOneCall(*answer, time(nullptr), *next);
  if (!isComplete(*next)) return FetchStatus::Incomplete;
  result = *next;
  return status;
}

FetchStatus OpenWeatherMap::fetchAir(AirData &result)
{
  WiFiClientSecure client;
  client.setCACert(cert_Sectigo_Public_Server_Authentication_Root_R46);
  const std::unique_ptr<owm_resp_air_pollution_t> answer(new (std::nothrow)
                                                             owm_resp_air_pollution_t());
  if (!answer) return FetchStatus::Incomplete;
  httpStatus = getOWMairpollution(client, *answer);
  const FetchStatus status = statusOf(httpStatus);
  if (status != FetchStatus::Ok) return status;
  AirData next;
  fromAirPollution(*answer, time(nullptr), next);
  if (!isComplete(next)) return FetchStatus::Incomplete;
  result = next;
  return status;
}
#endif

}
