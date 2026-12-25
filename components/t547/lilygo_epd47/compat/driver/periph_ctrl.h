#pragma once
// ESP-IDF 6 removed this header, which LilyGo-EPD47's i2s_data_bus.c still includes. Its only use is in
// i2s_deinit(), which nothing calls: it turns off the I2S1 clock, whose constant is gone as well. On the
// ESP32-S3 the bus is the LCD peripheral, and the esp_lcd driver manages that clock.
#define periph_module_disable(module) ((void) 0)
