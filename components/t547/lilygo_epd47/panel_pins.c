#include "panel_pins.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <driver/gpio.h>
#include <soc/gpio_struct.h>

// The driver's pin map
#include "ed047tc1.h"

// CFG_DATA, CFG_CLK and CFG_STR are left out: they go to the shift register, which is always powered.
static const gpio_num_t PINS[] = {D0, D1, D2, D3, D4, D5, D6, D7, CKH, STH, CKV};
#define PIN_COUNT (sizeof(PINS) / sizeof(PINS[0]))

static uint32_t routing[PIN_COUNT];
static bool parked = false;

void panel_pins_park(void) {
  if (parked)
    return;
  for (size_t i = 0; i < PIN_COUNT; i++) {
    routing[i] = GPIO.func_out_sel_cfg[PINS[i]].val;
    gpio_set_level(PINS[i], 0);
    // Also routes the pin back to its plain GPIO level
    gpio_set_direction(PINS[i], GPIO_MODE_OUTPUT);
  }
  parked = true;
}

void panel_pins_restore(void) {
  if (!parked)
    return;
  for (size_t i = 0; i < PIN_COUNT; i++)
    GPIO.func_out_sel_cfg[PINS[i]].val = routing[i];
  parked = false;
}
