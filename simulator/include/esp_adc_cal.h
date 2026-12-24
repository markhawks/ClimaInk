// SPDX-License-Identifier: GPL-3.0-or-later
// There is no battery in the simulator.
#pragma once
#include <stdint.h>
enum esp_adc_cal_value_t
{
  ESP_ADC_CAL_VAL_EFUSE_VREF,
  ESP_ADC_CAL_VAL_EFUSE_TP,
  ESP_ADC_CAL_VAL_DEFAULT_VREF
};
struct esp_adc_cal_characteristics_t { uint32_t vref; };
enum { ADC_UNIT_1 = 1, ADC_ATTEN_11db = 3, ADC_WIDTH_BIT_12 = 3 };
inline esp_adc_cal_value_t esp_adc_cal_characterize(int, int, int, uint32_t,
                                                    esp_adc_cal_characteristics_t *)
{
  return ESP_ADC_CAL_VAL_DEFAULT_VREF;
}
inline uint32_t esp_adc_cal_raw_to_voltage(uint32_t,
                                           const esp_adc_cal_characteristics_t *)
{
  return 0;
}
