idf_component_register(
    SRCS "dm_power.c" "dm_ambient.c"
    INCLUDE_DIRS "include"
    REQUIRES dm_core esp_driver_gpio esp_driver_i2c esp_timer
)
