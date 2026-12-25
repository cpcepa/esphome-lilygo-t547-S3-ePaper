#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/// Detach the panel's signal pins from the LCD and RMT peripherals and drive them low.
/// Call after the panel supply is off: a pin that idles high would feed the unpowered panel.
void panel_pins_park(void);

/// Give the pins back to the peripherals. Does nothing if they are not parked.
void panel_pins_restore(void);

#ifdef __cplusplus
}
#endif
