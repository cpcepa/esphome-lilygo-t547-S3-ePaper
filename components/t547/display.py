import logging
from pathlib import Path

from esphome import git
import esphome.codegen as cg
from esphome.components import display, esp32_rmt
from esphome.components.esp32 import (
    CONF_CPU_FREQUENCY,
    VARIANT_ESP32S3,
    add_idf_component,
    include_builtin_idf_component,
    only_on_variant,
)
import esphome.config_validation as cv
from esphome.const import (
    CONF_FULL_UPDATE_EVERY,
    CONF_ID,
    CONF_INVERT_COLORS,
    PLATFORM_ESP32,
)
from esphome.core import CORE, EsphomeError
import esphome.final_validate as fv
from esphome.helpers import copy_file_if_changed

_LOGGER = logging.getLogger(__name__)

DEPENDENCIES = ["esp32", "psram"]

CONF_CLEAR_CYCLES = "clear_cycles"
CONF_DRIVER_REF = "driver_ref"
CONF_GREYSCALE = "greyscale"
CONF_KEEP_3V3_ON = "keep_3v3_on"

# T547::get_setup_priority() in t547.cpp
SETUP_PRIORITY = 810.0

DRIVER_URL = "https://github.com/Xinyuan-LilyGO/LilyGo-EPD47.git"
# Tip of the esp32s3 branch on 2026-12-11, the revision this component was built against
DRIVER_REF = "05491f9e5e0d6617dd5d7a0054ed959384ca25ac"
DRIVER_COMPONENT = "lilygo_epd47"
# The panel driver only. The library's font, JPEG, zlib and Arduino touch code is not needed:
# ESPHome has its own fonts, images and lilygo_t5_47 touchscreen platform.
DRIVER_FILES = (
    "ed047tc1.c",
    "ed047tc1.h",
    "epd_driver.c",
    "epd_driver.h",
    "i2s_data_bus.c",
    "i2s_data_bus.h",
    "rmt_pulse.c",
    "rmt_pulse.h",
    "utilities.h",
)
# This component's own build files, which go around the unmodified upstream sources
WRAPPER_FILES = (
    "CMakeLists.txt",
    "panel_pins.c",
    "panel_pins.h",
    "panel_tasks.c",
    "panel_tasks.h",
    "panel_rmt.h",
    "compat/rmt_compat.h",
    "compat/task_compat.h",
    "compat/driver/periph_ctrl.h",
)

t547_ns = cg.esphome_ns.namespace("t547")
T547 = t547_ns.class_("T547", display.DisplayBuffer)

CONFIG_SCHEMA = cv.All(
    display.FULL_DISPLAY_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(T547),
            cv.Optional(CONF_GREYSCALE, default=True): cv.boolean,
            cv.Optional(CONF_INVERT_COLORS, default=False): cv.boolean,
            cv.Optional(CONF_CLEAR_CYCLES, default=4): cv.int_range(min=1, max=10),
            # 1 makes every refresh a full one
            cv.Optional(CONF_FULL_UPDATE_EVERY, default=30): cv.int_range(
                min=1, max=1000
            ),
            # The switched 3.3 V rail: blue LED, side connectors and, on board V2.3, the I2C pull-ups
            cv.Optional(CONF_KEEP_3V3_ON, default=False): cv.boolean,
            cv.Optional(CONF_DRIVER_REF, default=DRIVER_REF): cv.git_ref,
        }
    ).extend(cv.polling_component_schema("60s")),
    only_on_variant(supported=[VARIANT_ESP32S3]),
    # The gate clock: one TX channel with one block of memory
    esp32_rmt.request_rmt_channels([("TX", 1)], SETUP_PRIORITY),
)


def _final_validate(config):
    frequency = fv.full_config.get()[PLATFORM_ESP32].get(CONF_CPU_FREQUENCY)
    if frequency != "240MHZ":
        _LOGGER.warning(
            "The LilyGo-EPD47 driver times its signals for a 240MHz CPU, but the CPU runs at %s. "
            "Set 'cpu_frequency: 240MHz' under 'esp32:'.",
            frequency,
        )
    esp32_rmt.final_validate_rmt_channels(config)
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


def _prepare_driver(ref: str) -> Path:
    """Fetch LilyGo-EPD47 and lay its panel driver out as an ESP-IDF component in the build directory."""
    try:
        repo_dir, _ = git.clone_or_update(
            url=DRIVER_URL,
            ref=ref,
            # A commit never changes; a branch or tag is checked once a day
            refresh=cv.source_refresh("never" if ref == DRIVER_REF else "1d"),
            domain=DRIVER_COMPONENT,
        )
    except cv.Invalid as err:
        raise EsphomeError(f"Could not fetch LilyGo-EPD47 at '{ref}': {err}") from err
    target = Path(CORE.relative_build_path(DRIVER_COMPONENT))
    wrapper = Path(__file__).parent / DRIVER_COMPONENT
    sources = {name: wrapper / name for name in WRAPPER_FILES}
    sources |= {f"src/{name}": repo_dir / "src" / name for name in DRIVER_FILES}
    for name, source in sources.items():
        if not source.is_file():
            raise EsphomeError(
                f"{source.name} is missing from LilyGo-EPD47 at '{ref}'. "
                f"Remove '{CONF_DRIVER_REF}' to use the tested revision."
            )
        destination = target / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        copy_file_if_changed(source, destination)
    return target


async def to_code(config):
    include_builtin_idf_component("esp_lcd")
    include_builtin_idf_component("esp_driver_rmt")
    add_idf_component(
        name=DRIVER_COMPONENT, path=str(_prepare_driver(config[CONF_DRIVER_REF]))
    )

    var = cg.new_Pvariable(config[CONF_ID])
    await display.register_display(var, config)
    esp32_rmt.register_rmt_channel(config)
    await display.add_writer(var, config)
    cg.add(var.set_greyscale(config[CONF_GREYSCALE]))
    cg.add(var.set_invert_colors(config[CONF_INVERT_COLORS]))
    cg.add(var.set_clear_cycles(config[CONF_CLEAR_CYCLES]))
    cg.add(var.set_keep_3v3_on(config[CONF_KEEP_3V3_ON]))
    cg.add(var.set_full_update_every(config[CONF_FULL_UPDATE_EVERY]))
