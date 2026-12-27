#pragma once
#include <driver/temperature_sensor.h>
#include <esp_system.h>
#include <math.h>

// Serial diagnostics only, at the existing 3-second reporting interval.
// Range limits are for measurement validity, not a safety rating.
inline void reportZeroTemperature(unsigned stations) {
  static temperature_sensor_handle_t sensor=nullptr;
  static esp_err_t status=ESP_OK;
  if(!sensor && status==ESP_OK) {
    temperature_sensor_config_t config=TEMPERATURE_SENSOR_CONFIG_DEFAULT(20,100);
    status=temperature_sensor_install(&config,&sensor);
    if(status==ESP_OK) {
      status=temperature_sensor_enable(sensor);
      if(status!=ESP_OK) {
        temperature_sensor_uninstall(sensor);
        sensor=nullptr;
      }
    }
  }
  float c=NAN;
  esp_err_t readStatus=status;
  if(sensor && status==ESP_OK) readStatus=temperature_sensor_get_celsius(sensor,&c);
  Serial.printf("THERM ms=%lu reset=%d clients=%u ",(unsigned long)millis(),
                int(esp_reset_reason()),stations);
  if(readStatus==ESP_OK && isfinite(c) && c>=20.0f && c<=100.0f)
    Serial.printf("die_c=%.1f\n",c);
  else
    Serial.printf("unavailable=%s\n",readStatus==ESP_OK?"range":esp_err_to_name(readStatus));
}
