idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES dm_core dm_lights dm_net dm_provision dm_telemetry dm_eink dm_update nvs_flash esp_pm app_update
             esp_timer
             esp_driver_gpio esp_driver_usb_serial_jtag esp_hw_support
)
