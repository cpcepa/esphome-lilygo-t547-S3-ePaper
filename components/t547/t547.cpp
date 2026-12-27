#include "t547.h"

#ifdef USE_ESP32

#include <cstring>

#include <esp_heap_caps.h>

#include "esphome/components/display/display_color_utils.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

// LilyGo-EPD47. The header has its own extern "C" guards.
#include "epd_driver.h"
#include "panel_pins.h"
#include "panel_rmt.h"
#include "panel_tasks.h"

#include "frame_diff.h"

namespace esphome::t547 {

static const char *const TAG = "t547";

// Two pixels per byte
static constexpr size_t ROW_BYTES = EPD_WIDTH / 2;
static constexpr size_t BUFFER_SIZE = ROW_BYTES * EPD_HEIGHT;
// Same pulse length as the driver's epd_clear(), in microseconds
static constexpr int32_t CLEAR_CYCLE_TIME = 50;
// Lets the panel voltages rise again after the board's 3.3 V rail was off. A partial refresh needs this:
// it has no clear cycles that would make up for weak first frames.
static constexpr uint32_t POWER_ON_DELAY_MS = 20;

// Before the RMT LED strips and remotes at HARDWARE, which may take all RMT memory. The driver aborts if it gets
// none. Keep in sync with SETUP_PRIORITY in display.py.
float T547::get_setup_priority() const { return setup_priority::HARDWARE + 10.0f; }

int T547::get_width_internal() { return EPD_WIDTH; }
int T547::get_height_internal() { return EPD_HEIGHT; }

void T547::setup() {
  // Also clears the buffer
  this->init_internal_(BUFFER_SIZE);
  if (this->buffer_ == nullptr) {
    this->mark_failed();
    return;
  }
  if (this->full_update_every_ > 1) {
    RAMAllocator<uint8_t> allocator(RAMAllocator<uint8_t>::ALLOC_EXTERNAL);
    this->shown_ = allocator.allocate(BUFFER_SIZE);
    this->draw_ = allocator.allocate(BUFFER_SIZE);
    if (this->shown_ == nullptr || this->draw_ == nullptr) {
      ESP_LOGW(TAG, "Not enough PSRAM for partial refresh, using full refreshes");
      this->full_update_every_ = 1;
    }
  }
  panel_tasks_start();
  epd_init();
  // epd_init() switches the 3.3 V rail on
  if (!this->keep_3v3_on_) {
    epd_poweroff_all();
    panel_pins_park();
  }
}

void T547::update() {
  this->do_update_();
  this->display();
}

void T547::display() {
  if (this->buffer_ == nullptr || this->is_failed())
    return;
  const uint32_t start = millis();
  const bool was_powered = this->powered_;
  const bool full = this->full_update_due_ || this->partial_updates_ + 1 >= this->full_update_every_;
  if (full) {
    this->power_on();
    this->display_full_();
  } else if (!this->display_partial_()) {
    ESP_LOGD(TAG, "Nothing changed");
    return;
  }
  if (!was_powered)
    this->power_off();
  if (panel_rmt_reset_stuck()) {
    // The panel's content is unknown now
    this->full_update_due_ = true;
    this->status_set_warning();
    return;
  }
  this->status_clear_warning();
  ESP_LOGD(TAG, "%s refresh took %u ms, internal RAM free: %u bytes, largest block: %u", full ? "Full" : "Partial",
           (unsigned) (millis() - start), (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}

void T547::display_full_() {
  epd_clear_area_cycles(epd_full_screen(), this->clear_cycles_, CLEAR_CYCLE_TIME);
  App.feed_wdt();
  epd_draw_image(epd_full_screen(), this->buffer_, BLACK_ON_WHITE);
  App.feed_wdt();
  this->partial_updates_ = 0;
  this->full_update_due_ = false;
  if (this->full_update_every_ > 1)
    memcpy(this->shown_, this->buffer_, BUFFER_SIZE);
}

bool T547::display_partial_() {
  const RefreshBand band = prepare_partial(this->shown_, this->buffer_, this->draw_, ROW_BYTES, EPD_HEIGHT);
  if (band.empty())
    return false;
  const Rect_t area = {.x = 0, .y = band.top, .width = EPD_WIDTH, .height = band.bottom - band.top};
  const size_t offset = band.top * ROW_BYTES;
  this->power_on();
  if (band.erase) {
    // Lightens each pixel for as long as drawing it had darkened it
    epd_draw_image(area, this->shown_ + offset, WHITE_ON_WHITE);
    App.feed_wdt();
  }
  if (band.draw) {
    epd_draw_image(area, this->draw_ + offset, BLACK_ON_WHITE);
    App.feed_wdt();
  }
  memcpy(this->shown_ + offset, this->buffer_ + offset, area.height * ROW_BYTES);
  this->partial_updates_++;
  ESP_LOGV(TAG, "Refreshed rows %d to %d", band.top, band.bottom - 1);
  return true;
}

void T547::clean() {
  if (this->buffer_ == nullptr || this->is_failed())
    return;
  const bool was_powered = this->powered_;
  this->power_on();
  epd_clear_area_cycles(epd_full_screen(), this->clear_cycles_, CLEAR_CYCLE_TIME);
  App.feed_wdt();
  if (!was_powered)
    this->power_off();
  this->full_update_due_ = false;
  this->partial_updates_ = 0;
  if (this->full_update_every_ > 1)
    memset(this->shown_, 0xFF, BUFFER_SIZE);
}

void T547::power_on() {
  if (this->powered_ || this->buffer_ == nullptr)
    return;
  epd_poweron();
  panel_pins_restore();
  delay(POWER_ON_DELAY_MS);
  this->powered_ = true;
}

void T547::power_off() {
  if (!this->powered_)
    return;
  // Takes the panel voltages down in order, but leaves the 3.3 V rail and with it the blue LED on
  epd_poweroff();
  if (!this->keep_3v3_on_) {
    epd_poweroff_all();
    panel_pins_park();
  }
  this->powered_ = false;
}

void T547::on_powerdown() {
  // The driver's pins are only set up once setup() got past the buffer
  if (this->buffer_ == nullptr)
    return;
  epd_poweroff_all();
  panel_pins_park();
  this->powered_ = false;
}

uint8_t T547::to_panel_gray_(Color color) const {
  uint8_t level = display::ColorUtil::color_to_grayscale4(color);
  // By default a lit color is ink, so COLOR_ON text comes out black on white paper
  if (!this->invert_colors_)
    level = 15 - level;
  if (!this->greyscale_)
    level = level < 8 ? 0 : 15;
  return level << 4;
}

void T547::clear() { this->fill(this->invert_colors_ ? Color::WHITE : display::COLOR_OFF); }

void T547::fill(Color color) {
  if (this->buffer_ == nullptr)
    return;
  if (this->is_clipping()) {
    DisplayBuffer::fill(color);
    return;
  }
  const uint8_t gray = this->to_panel_gray_(color);
  memset(this->buffer_, gray | (gray >> 4), BUFFER_SIZE);
}

void HOT T547::draw_absolute_pixel_internal(int x, int y, Color color) {
  if (this->buffer_ == nullptr)
    return;
  // Checks the bounds itself
  epd_draw_pixel(x, y, this->to_panel_gray_(color), this->buffer_);
}

void T547::dump_config() {
  LOG_DISPLAY("", "T547", this);
  ESP_LOGCONFIG(TAG,
                "  Greyscale: %s\n"
                "  Invert colors: %s\n"
                "  Clear cycles: %u\n"
                "  Full update every: %u\n"
                "  Keep 3.3 V on: %s",
                YESNO(this->greyscale_), YESNO(this->invert_colors_), this->clear_cycles_, this->full_update_every_,
                YESNO(this->keep_3v3_on_));
  LOG_UPDATE_INTERVAL(this);
}

}  // namespace esphome::t547

#endif  // USE_ESP32
