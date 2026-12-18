#
# Copyright (c) 2026 Smart Transit Device Project (PIXPAPER-213-C 4-Color)
#

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(nrf9151_pixpaper_213c)

# Certificate include generation
set(cert_file cert/odpt_root_ca.pem)
set(inc_file ${CMAKE_CURRENT_BINARY_DIR}/odpt_root_ca.pem.inc)
generate_inc_file_for_target(app ${cert_file} ${inc_file})

target_sources(app PRIVATE
    src/main.c
    src/epaper_213c.c
    src/font_japanese.c
    src/station_finder.c
    src/station_timetable.c
    src/time_service.c
    src/gnss_service.c
    src/odpt_service.c
)

target_include_directories(app PRIVATE
    src
    ${CMAKE_CURRENT_BINARY_DIR}
)
