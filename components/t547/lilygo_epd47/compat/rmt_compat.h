#pragma once
// Force-included into LilyGo-EPD47's rmt_pulse.c.
//
// pulse_ckv_ticks() passes a symbol on its stack to rmt_transmit() and may return before it is sent.
// With the RMT driver of ESP-IDF 5 and later, a pulse that is requested while the previous one still
// runs is only queued. It is then read from a stack frame that is gone, and the row data gets ahead
// of the gate clock. The legacy driver, which the code was written for, waited for the previous pulse
// first. Do the same here, and keep the symbol in static memory.

#include <string.h>

#include <driver/rmt_encoder.h>
#include <driver/rmt_tx.h>
#include <soc/soc_caps.h>

// The driver asks for 64 symbols of RMT memory, which is two of the ESP32-S3's four TX blocks of 48.
// It never sends more than one symbol at a time, so take one block and leave the rest to LED strips and the like.
static inline esp_err_t t547_rmt_new_tx_channel(const rmt_tx_channel_config_t *config, rmt_channel_handle_t *channel) {
  rmt_tx_channel_config_t small = *config;
  small.mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL;
  return rmt_new_tx_channel(&small, channel);
}

static inline esp_err_t t547_rmt_transmit(rmt_channel_handle_t channel, rmt_encoder_handle_t encoder,
                                          const void *payload, size_t payload_bytes,
                                          const rmt_transmit_config_t *config) {
  static rmt_symbol_word_t symbol;
  if (payload_bytes != sizeof(symbol))
    return ESP_ERR_INVALID_SIZE;
  esp_err_t err = rmt_tx_wait_all_done(channel, -1);
  if (err != ESP_OK)
    return err;
  memcpy(&symbol, payload, sizeof(symbol));
  return rmt_transmit(channel, encoder, &symbol, sizeof(symbol), config);
}

#define rmt_new_tx_channel t547_rmt_new_tx_channel
#define rmt_transmit t547_rmt_transmit
