# Builds the unmodified LilyGo-EPD47 panel driver on ESP-IDF 5.5 and 6.x.
# display.py puts the upstream files in src/.
idf_component_register(
  SRCS "src/ed047tc1.c" "src/epd_driver.c" "src/i2s_data_bus.c" "src/rmt_pulse.c"
       "panel_pins.c" "panel_tasks.c"
  INCLUDE_DIRS "src" "."
  PRIV_INCLUDE_DIRS "compat"
  REQUIRES esp_driver_gpio
  PRIV_REQUIRES esp_driver_rmt esp_lcd esp_hw_support esp_rom heap soc hal
)

# The sources test ESP_IDF_VERSION_MAJOR without including its header, and then
# pick the legacy drivers that ESP-IDF 6 removed.
target_compile_options(${COMPONENT_LIB} PRIVATE "SHELL:-include esp_idf_version.h" -Wno-attributes)
set_source_files_properties("src/epd_driver.c" PROPERTIES COMPILE_OPTIONS
  "-include;${CMAKE_CURRENT_LIST_DIR}/compat/task_compat.h")
set_source_files_properties("src/rmt_pulse.c" PROPERTIES COMPILE_OPTIONS
  "-include;${CMAKE_CURRENT_LIST_DIR}/compat/rmt_compat.h")
