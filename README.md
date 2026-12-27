# t547: LilyGo T5 4.7" S3 e-paper for ESPHome 2026.12.2

An ESPHome display component for the LilyGo T5 4.7" S3 (T5 4.7 Plus, ED047TC1, 960x540, 16 greys).
The panel driver is [Xinyuan-LilyGO/LilyGo-EPD47](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47).
ESPHome downloads it at build time, and none of its files are changed or copied into this repository.

This component, its examples and this README were written by Claude (Anthropic's AI model, Claude Opus 5.6), and
tested in part on a real board by the repository owner. See [Test status](#test-status) and
[References](#references).

Not supported: the original ESP32 T5 4.7", and the T5 S3 **Pro**, for which ESPHome has `epaper_parallel`.

NOTE: No warranty is provided. If anything goes wrong, whether it's hardware or software, you're responsible for it.

I've been using my LilyGo T5 4.7" S3 as a bedside clock, but finding a working ESPHome solution wasn't easy.
So, I decided to take matters into my own hands and put together this code for my own use.

I'm releasing it here for anyone who's been as frustrated as I was. Hopefully, it saves you some time and effort!


## Use

Copy this folder next to your YAML, or push it to a git repository, then:

```yaml
external_components:
  - source: {type: local, path: components}
    components: [t547]

display:
  - platform: t547
    id: epaper
    update_interval: never
    lambda: |-
      it.filled_circle(480, 270, 100);
```

`examples/basic.yaml` is the smallest working config. `examples/full.yaml` is a minute clock with Home
Assistant, touch, button and battery voltage. Both load the component from `../components`.

| Option | Default | Meaning |
| --- | --- | --- |
| `greyscale` | `true` | `false` rounds every pixel to black or white |
| `invert_colors` | `false` | See below |
| `full_update_every` | `30` | Every how many refreshes the full panel is redrawn. `1` turns partial refresh off |
| `clear_cycles` | `4` | Black/white flashes before each full refresh, 1 to 10. Fewer is faster but leaves more ghosting |
| `keep_3v3_on` | `false` | `true` keeps the board's switched 3.3 V rail on between updates. See Power |
| `driver_ref` | tested commit | LilyGo-EPD47 branch, tag or commit to build |

All standard display options (`lambda`, `pages`, `rotation`, `update_interval`, ...) work too.

**Colours.** By default a lit colour is ink: `COLOR_ON` and white draw black, and the page starts white.
That suits text. Greyscale photos would come out negative, so set `invert_colors: true` for those. White is
then white, the page still starts white, and text needs an explicit `Color::BLACK`.

**Partial refresh.** An update compares the new picture with the one on the panel, erases the changed pixels
and draws their new value, without flashing. If nothing changed, the panel is left alone. The time depends on
how many rows lie between the first and the last change, so keep things that change together close together.
Slight ghosting builds up until the next full refresh. If you see too much, lower `full_update_every`.
The first update after boot or deep sleep is always a full one.

**Power.** After each update the component switches off the panel and the board's switched 3.3 V rail, which also
feeds the blue LED. The LED therefore lights only during an update. The ESP32-S3, Wi-Fi and touch panel are on
another supply and keep running. The switched rail also feeds the 3V3 pins of the side connectors. On board V2.3
it feeds the I2C pull-ups as well, so touch or the clock chip may become unreliable while it is off. In either
case set `keep_3v3_on: true`; the blue LED then stays on. V2.4 has its I2C pull-ups on the permanent supply.

While the rail is off, the component also drives the panel's signal pins low. The driver alone would leave some of
them high, which can feed current into the unpowered panel.

`power_management` saves nothing at present: the driver's RMT channel stays on, and ESP-IDF then holds the CPU at
full speed and prevents light sleep.

**From lambdas.** `request_full_update()` makes the next update a full one. `id(epaper).power_on()` and `power_off()` switch the panel supply, `clean()` flashes the
panel white. Updates switch the supply themselves. Use `power_on()` only for the battery voltage,
which reads correctly only while the supply is on (see `full.yaml`).

## Which framework: ESP-IDF

Use `type: esp-idf`. ESPHome 2026.12.2 defaults to ESP-IDF 6.1.1, and its Arduino 4.0.0 is a layer on top
of the same ESP-IDF 6.1.1.

| | ESP-IDF | Arduino |
| --- | --- | --- |
| Driver code | Its four panel files only call ESP-IDF | The same calls, so nothing gained |
| ESP-IDF 6 breakage | Has to be fixed | Has to be fixed all the same |
| LilyGo's touch code | Not usable (needs `Wire`) | Usable, but ESPHome has `lilygo_t5_47` built in |
| Build | No extra layer | Also builds the Arduino core |

The component does not block Arduino, but that build is untested.

## How the driver is linked

LilyGo-EPD47 cannot be added directly to ESPHome 2026.12.2:

- Under `libraries:` it is rejected, because its `library.json` lists only `esp32` and `arduino`.
- As an ESP-IDF component it does not compile on ESP-IDF 6.

So `display.py` fetches a pinned commit, copies the panel files into the build directory, and adds the
`CMakeLists.txt` and small helper files from `components/t547/lilygo_epd47/`:

| Problem in the driver on ESP-IDF 6 | Fix |
| --- | --- |
| Tests `ESP_IDF_VERSION_MAJOR` without including its header, so `rmt_pulse.c` picks the removed RMT driver | Header is force-included |
| Includes the removed `driver/periph_ctrl.h` | Stand-in header |
| Creates two tasks with 8 KB of RAM each for every frame, and hangs if that fails | `task_compat.h` runs them on two permanent tasks |
| Takes 96 KB of internal RAM at boot | `task_compat.h` moves the lookup table to PSRAM and shortens the row queue |
| Waits forever for a gate pulse | `rmt_compat.h` gives up after 50 ms and logs an error |
| Reserves two RMT memory blocks but needs one | `rmt_compat.h` asks for one |
| Queues gate pulses from a stack variable that may be gone, and no longer waits for the previous pulse | `rmt_compat.h` waits and keeps the pulse in static memory |

The driver compiles without the last five, but then may run out of RAM and hang, blocks LED strips, or smear rows.

## Coming from SrLPZ/esphome-lilygo-t547plus

- Change `type: arduino` to `esp-idf`. Remove `platformio_options`, `libraries` and the `CONFIG_SPIRAM_*`
  options, and add the `psram:` block from `basic.yaml`.
- Remove the `scan_on()` and `scan_off()` calls. Each update now powers the panel up and down.
- The page and text colours are the same.

## Limits

- An update blocks ESPHome while the panel refreshes: an estimated 0.35 to 0.5 seconds when a line of large
  digits changes, and 1.3 to 2 seconds for a full refresh. The log shows the real time. A "took a long time"
  warning is normal.
- The display takes about 16 KB of internal RAM, all of it reserved at boot. The debug log shows what is left after
  each refresh. PSRAM use is 317 KB, or 824 KB with partial refresh.
- The driver uses one RMT TX channel with one memory block of 48 symbols. That leaves three TX channels and
  144 symbols, or more if nothing uses RMT to receive, so `esp32_rmt_led_strip` works with its default settings.
  ESPHome warns during the build if RMT memory runs out.
- GPIO 0 to 8, 12, 13, 38, 40 and 41 belong to the panel.

## Test status

Tested with ESPHome 2026.12.2, mostly without the board.

| Check | Result |
| --- | --- |
| Compile on ESP-IDF 6.1.1 and 5.5.6 | Pass |
| `full.yaml` | Config valid. Compiled without `api` and mDNS, and with SNTP time |
| Frame buffer in the ESP32-S3 emulator: greys, text, clipping, 0 and 90 degree rotation | Correct |
| Partial refresh: LilyGo's `epd_driver.c` driving a simulated panel, over 60 random changes | Every pixel gets the same drive as in a full draw |
| Parking and restoring the signal pins, against mocked registers | Routing is restored exactly |
| RMT memory shared with an `esp32_rmt_led_strip` at its default 192 symbols, in the emulator | Both get a channel |
| Refresh with 9 KB of internal RAM left, in the emulator | Works. The version before hung |
| Blue LED off between updates, on a real board | Confirmed by the user |
| Power use on USB, measured by the owner | 1 W before the signal pins were parked, 0.78 W after. 0.45 W without `bluetooth_proxy` |
| Panel signals, ghosting, refresh times, touch, battery | Need the board |
| Arduino 4.0.0 | Not built |

## References

- [Xinyuan-LilyGO/LilyGo-EPD47](https://github.com/Xinyuan-LilyGO/LilyGo-EPD47): the panel driver this component
  downloads and builds, and the source of the board schematics. GPL-3.0.
- [SrLPZ/esphome-lilygo-t547plus](https://github.com/SrLPZ/esphome-lilygo-t547plus): the earlier ESPHome component
  used as a reference, a fork of [nickolay/esphome-lilygo-t547plus](https://github.com/nickolay/esphome-lilygo-t547plus).
  ESPHome License: C++ under GPL-3.0, Python under MIT.

## License

GPL-3.0, see [LICENSE](LICENSE). It is not MIT because the component is built together with LilyGo-EPD47 and
ESPHome's C++ code, which are both GPL-3.0.
