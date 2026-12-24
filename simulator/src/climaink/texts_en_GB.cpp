// SPDX-License-Identifier: GPL-3.0-or-later
// British English. The original locale file is compiled again in a namespace, because the
// firmware selects a single language at compile time. Its C tables need other names.
#include "texts.h"
#include "_locale.h"

#define AQI_SCALE               enGB_AQI_SCALE
#define AUSTRALIA_AQI_TXT       enGB_AUSTRALIA_AQI_TXT
#define CANADA_AQHI_TXT         enGB_CANADA_AQHI_TXT
#define CHINA_AQI_TXT           enGB_CHINA_AQI_TXT
#define EUROPEAN_UNION_CAQI_TXT enGB_EUROPEAN_UNION_CAQI_TXT
#define HONG_KONG_AQHI_TXT      enGB_HONG_KONG_AQHI_TXT
#define INDIA_AQI_TXT           enGB_INDIA_AQI_TXT
#define SINGAPORE_PSI_TXT       enGB_SINGAPORE_PSI_TXT
#define SOUTH_KOREA_CAI_TXT     enGB_SOUTH_KOREA_CAI_TXT
#define UNITED_KINGDOM_DAQI_TXT enGB_UNITED_KINGDOM_DAQI_TXT
#define UNITED_STATES_AQI_TXT   enGB_UNITED_STATES_AQI_TXT

namespace enGB
{
#include "locales/locale_en_GB.inc"
}

namespace climaink
{

const Texts &textsEnGB()
{
  static const Texts texts = [] {
    Texts t{};
    t.days = enGB::LC_ABDAY;
    t.fullDays = enGB::LC_DAY;
    t.fullMonths = enGB::LC_MON;
    t.compass = enGB::COMPASS_POINT_NOTATION;
    t.caqi = enGB::EUROPEAN_UNION_CAQI_TXT;
    t.sunrise = enGB::TXT_SUNRISE;
    t.sunset = enGB::TXT_SUNSET;
    t.wind = enGB::TXT_WIND;
    t.humidity = enGB::TXT_HUMIDITY;
    t.pressure = enGB::TXT_PRESSURE;
    t.airQuality = enGB::TXT_AIR_QUALITY;
    t.feelsLike = enGB::TXT_FEELS_LIKE;

    // Names used by the European Environment Agency.
    static const char *const EAQI[6] = {"Good", "Fair", "Moderate",
                                        "Poor", "Very poor", "Extremely poor"};
    t.eaqi = EAQI;
    t.updated = "Updated";
    t.placeUnknown = "Location not set";
    t.comfortable = "Comfortable";
    t.dry = "Dry";
    t.humid = "Humid";
    t.cold = "Cold";
    t.hot = "Hot";
    t.comfortUnknown = "Comfort not available";
    t.timeUnknown = "Time not synchronised";
    t.outdoor = "Outdoor";
    t.indoor = "Indoor";
    t.old = "old";
    t.offline = "Sensor offline";
    t.forecast = "Forecast";
    t.fromForecast = "forecast";
    t.frostWarning = "Frost warning";
    t.expected = "expected";
    t.noWarnings = "No weather warnings";
    t.noFrost = "No frost expected. Official alerts not available";
    t.warningsUnavailable = "Warnings not available";
    t.rising = "Rising";
    t.steady = "Steady";
    t.falling = "Falling";
    t.trendUnknown = "Trend unknown";
    t.next12Hours = "Next 12 hours";
    t.temperature = "Temperature";
    t.temperatureShort = "Temp.";
    t.precipitation = "Precipitation";
    t.precipitationShort = "Precip.";
    t.forecastUnavailable = "Forecast not available";
    t.notAvailable = "Not available";
    t.noUsb = "No USB";
    t.in = "In";
    t.out = "Out";
    t.charged = "full";
    t.off = "off";
    t.offlineWord = "offline";
    t.weak = "weak"; // the icon alone is just a dot
    return t;
  }();
  return texts;
}

}
