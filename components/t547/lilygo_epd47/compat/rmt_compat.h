#pragma once
// Force-included into LilyGo-EPD47's rmt_pulse.c.
//
// pulse_ckv_ticks() passes a symbol on its stack to rmt_transmit() and may return before it is sent.
// With the RMT driver of ESP-IDF 5 and later, a pulse that is requested while the previous one still
// runs is only queued. It is then read from a stack frame that is gone, and the row data gets ahead
// of the gate clock. The legacy driver, which the code was written for, waited for the previous pulse
// first. Do the same here, and keep the symbol in static memory.

#include <stdbool.h>
#include <string.h>

#include <driver/rmt_encoder.h>
#include <driver/rmt_tx.h>
#include <esp_log.h>
#include <soc/soc_caps.h>

#include "panel_rmt.h"

// The driver asks for 64 symbols of RMT memory, which is two of the ESP32-S3's four TX blocks of 48.
// It never sends more than one symbol at a time, so take one block and leave the rest to LED strips and the like.
static inline esp_err_t t547_rmt_new_tx_channel(const rmt_tx_channel_config_t *config, rmt_channel_handle_t *channel) {
  rmt_tx_channel_config_t small = *config;
  small.mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL;
  return rmt_new_tx_channel(&small, channel);
}

// A pulse takes at most 0.1 ms. If one does not end, skip the rest of this refresh instead of waiting forever,
// which would end in a watchdog restart.
#define T547_PULSE_TIMEOUT_MS 50
static bool t547_stuck = false;

bool panel_rmt_reset_stuck(void) {
  const bool was_stuck = t547_stuck;
  t547_stuck = false;
  return was_stuck;
}

static inline esp_err_t t547_rmt_wait(rmt_channel_handle_t channel) {
  if (t547_stuck)
    return ESP_ERR_TIMEOUT;
  esp_err_t err = rmt_tx_wait_all_done(channel, T547_PULSE_TIMEOUT_MS);
  if (err == ESP_OK)
    return ESP_OK;
  t547_stuck = true;
  ESP_LOGE("t547", "Gate pulse did not end, giving up on this refresh");
  // Drops the pulse
  rmt_disable(channel);
  rmt_enable(channel);
  rmt_tx_wait_all_done(channel, 0);
  return err;
}

static inline esp_err_t t547_rmt_transmit(rmt_channel_handle_t channel, rmt_encoder_handle_t encoder,
                                          const void *payload, size_t payload_bytes,
                                          const rmt_transmit_config_t *config) {
  static rmt_symbol_word_t symbol;
  if (payload_bytes != sizeof(symbol))
    return ESP_ERR_INVALID_SIZE;
  esp_err_t err = t547_rmt_wait(channel);
  if (err != ESP_OK)
    return err;
  memcpy(&symbol, payload, sizeof(symbol));
  return rmt_transmit(channel, encoder, &symbol, sizeof(symbol), config);
}

#define rmt_new_tx_channel t547_rmt_new_tx_channel
#define rmt_transmit t547_rmt_transmit
#define rmt_tx_wait_all_done(channel, timeout) t547_rmt_wait(channel)
