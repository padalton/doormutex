idf_component_register(
    SRCS "dm_update.c"
    INCLUDE_DIRS "include"
    REQUIRES dm_core
    PRIV_REQUIRES esp_https_ota esp_http_client app_update mbedtls esp_app_format
)
