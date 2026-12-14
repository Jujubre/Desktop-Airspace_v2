#pragma once
#include <stdint.h>

namespace micro_radar {
enum class WeatherIcon : uint8_t { Unknown, Clear, PartlyCloudy, Cloudy, Rain, Snow, Thunderstorm, Fog, FreezingRain };
struct WeatherConditions {
  WeatherIcon icon {};
  char description[28] {};
  char wind[28] {};
  char visibility[16] {};
  char ceiling[18] {};
  char category[6] {};
};
struct WeatherForecast {
  uint32_t from {}, to {};
  char change[12] {};
  WeatherConditions conditions {};
};
constexpr uint8_t kWeatherForecastLimit = 24;
struct WeatherSnapshot {
  char metarStation[8] {}, tafStation[8] {};
  float metarDistanceNm {}, tafDistanceNm {};
  char temperature[16] {};
  WeatherConditions current {};
  char rawMetar[768] {}, rawTaf[4096] {};
  bool metarTruncated {}, tafTruncated {};
  uint32_t observedAt {}, tafIssuedAt {}, tafFrom {}, tafTo {};
  uint32_t referenceEpoch {}, receivedMs {};
  WeatherForecast forecasts[kWeatherForecastLimit] {};
  uint8_t forecastCount {};
  bool hasMetar {}, hasTaf {}, loading {}, updateFailed {};
  char status[64] {};
};
}  // namespace micro_radar
