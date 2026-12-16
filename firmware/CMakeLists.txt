# doormutex traffic light firmware (ESP-IDF, ESP32-C6).
#   idf.py set-target esp32c6 build
cmake_minimum_required(VERSION 3.16)

# Shown in HA, Improv and the logs; release builds override it from the tag.
if(NOT DEFINED PROJECT_VER)
    set(PROJECT_VER "0.1.0-dev")
endif()

# One image per board. The board's name is part of the project name, which
# every image carries in its header: an update over the air takes only an
# image for the board it runs on (pins, fuel gauge and LED supply differ).
if(NOT DEFINED DM_BOARD)
    if("${SDKCONFIG_DEFAULTS}" MATCHES "sdkconfig\\.defaults\\.pcb")
        set(DM_BOARD "pcb-v1")
    else()
        set(DM_BOARD "devkit")
    endif()
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(doormutex-${DM_BOARD})
