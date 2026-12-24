// SPDX-License-Identifier: GPL-3.0-or-later
// Weather services behind common interfaces, one for each kind of data: forecast and air
// quality have separate settings. No automatic change of provider after an error.
#pragma once
#include "https_download.h"
#include "weather.h"

namespace climaink
{

// The result changes only with FetchStatus::Ok: after an error the last good data is still
// there, with its age.
class ForecastProvider
{
public:
  virtual ~ForecastProvider() = default;
  virtual FetchStatus fetchForecast(Forecast &result) = 0;
};

class AirQualityProvider
{
public:
  virtual ~AirQualityProvider() = default;
  virtual FetchStatus fetchAir(AirData &result) = 0;
};

// Free without a key for non-commercial use, CC BY 4.0: show the attribution.
class OpenMeteo : public ForecastProvider, public AirQualityProvider
{
public:
  // Other authorities are only for the test of a wrong certificate.
  explicit OpenMeteo(const char *authorities = nullptr);
  FetchStatus fetchForecast(Forecast &result) override;
  FetchStatus fetchAir(AirData &result) override;

  DownloadReport report; // of the last download

private:
  const char *authorities;
};

// Uses the original download functions. Needs a key, and One Call 3.0 a subscription.
class OpenWeatherMap : public ForecastProvider, public AirQualityProvider
{
public:
  FetchStatus fetchForecast(Forecast &result) override;
  FetchStatus fetchAir(AirData &result) override;

  int httpStatus = 0; // of the last download
};

}
