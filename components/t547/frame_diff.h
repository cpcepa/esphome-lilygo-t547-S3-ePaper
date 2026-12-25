#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

// Plain C++ without ESPHome or ESP-IDF, so that it can be tested on a computer.
namespace esphome::t547 {

/// The rows [top, bottom) that a partial refresh drives, and which of its two passes have work.
struct RefreshBand {
  int top{0};
  int bottom{0};
  bool erase{false};
  bool draw{false};
  bool empty() const { return this->top == this->bottom; }
};

/// Compare two frames of 4 bit pixels and prepare a partial refresh.
///
/// The driver leaves white (0xF) pixels alone in both passes, so every pixel that stays the same is made
/// white. Within the band, `shown` becomes the picture to erase and `draw` the picture to draw.
/// Nothing is written if the frames are equal.
inline RefreshBand prepare_partial(uint8_t *shown, const uint8_t *next, uint8_t *draw, size_t row_bytes, int rows) {
  RefreshBand band;
  int top = 0;
  while (top < rows && memcmp(shown + top * row_bytes, next + top * row_bytes, row_bytes) == 0)
    top++;
  if (top == rows)
    return band;
  int last = rows - 1;
  while (memcmp(shown + last * row_bytes, next + last * row_bytes, row_bytes) == 0)
    last--;

  band.top = top;
  // The driver cuts the pulse of an area's last row short unless it is the panel's last row.
  // Give it an unchanged row to do that to.
  band.bottom = last + 2 < rows ? last + 2 : rows;

  uint8_t all_erase = 0xFF, all_draw = 0xFF;
  for (size_t i = band.top * row_bytes, end = band.bottom * row_bytes; i < end; i++) {
    const uint8_t changed = shown[i] ^ next[i];
    uint8_t keep = 0;
    if ((changed & 0x0F) == 0)
      keep |= 0x0F;
    if ((changed & 0xF0) == 0)
      keep |= 0xF0;
    shown[i] |= keep;
    draw[i] = next[i] | keep;
    all_erase &= shown[i];
    all_draw &= draw[i];
  }
  band.erase = all_erase != 0xFF;
  band.draw = all_draw != 0xFF;
  return band;
}

}  // namespace esphome::t547
