#pragma once

#include "esphome/core/defines.h"

#ifdef USE_ESP32

#include "esphome/components/display/display_buffer.h"

namespace esphome::t547 {

class T547 : public display::DisplayBuffer {
 public:
  void setup() override;
  void update() override;
  void dump_config() override;
  void on_powerdown() override;
  float get_setup_priority() const override;

  void fill(Color color) override;
  void clear() override;
  display::DisplayType get_display_type() override {
    return this->greyscale_ ? display::DISPLAY_TYPE_GRAYSCALE : display::DISPLAY_TYPE_BINARY;
  }

  void set_greyscale(bool greyscale) { this->greyscale_ = greyscale; }
  void set_invert_colors(bool invert_colors) { this->invert_colors_ = invert_colors; }
  void set_clear_cycles(uint8_t clear_cycles) { this->clear_cycles_ = clear_cycles; }

  void set_full_update_every(uint16_t full_update_every) { this->full_update_every_ = full_update_every; }

  void set_keep_3v3_on(bool keep_3v3_on) { this->keep_3v3_on_ = keep_3v3_on; }

  /// Send the frame buffer to the panel: only the changed pixels, or everything when a full refresh is due.
  /// Blocks until the refresh is done.
  void display();
  /// Make the next refresh a full one, which removes ghosting.
  void request_full_update() { this->full_update_due_ = true; }
  /// Flash the panel to white without touching the frame buffer.
  void clean();

  /// Switch the panel supply. update() does this by itself; call these only for what shares the
  /// supply, such as the battery voltage divider. While on, the supply stays on across updates.
  void power_on();
  void power_off();

 protected:
  void draw_absolute_pixel_internal(int x, int y, Color color) override;
  int get_width_internal() override;
  int get_height_internal() override;

  void display_full_();
  /// Returns false if the picture has not changed.
  bool display_partial_();

  /// Panel gray in the high nibble: 0x00 is black, 0xF0 is white.
  uint8_t to_panel_gray_(Color color) const;

  uint8_t *shown_{nullptr};  // what is on the panel; only with partial refresh
  uint8_t *draw_{nullptr};   // scratch for the draw pass
  uint16_t full_update_every_{1};
  uint16_t partial_updates_{0};    // since the last full refresh
  bool full_update_due_{true};     // the panel's content is unknown after boot
  bool greyscale_{true};
  bool invert_colors_{false};
  bool powered_{false};
  bool keep_3v3_on_{false};
  uint8_t clear_cycles_{4};
};

}  // namespace esphome::t547

#endif  // USE_ESP32
