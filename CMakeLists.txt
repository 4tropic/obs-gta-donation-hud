cmake_minimum_required(VERSION 3.20)
project(gta-donation-hud VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(gta-donation-hud MODULE
  src/plugin.cpp
  src/hud_renderer.cpp
  src/net_clients.cpp
)

target_include_directories(gta-donation-hud PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(WIN32)
  target_compile_definitions(gta-donation-hud PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
  )
  target_link_libraries(gta-donation-hud PRIVATE
    winhttp
    gdiplus
    winmm
    user32
    gdi32
  )
endif()

if(DEFINED OBS_IMPORT_LIB AND EXISTS "${OBS_IMPORT_LIB}")
  target_link_libraries(gta-donation-hud PRIVATE "${OBS_IMPORT_LIB}")
elseif(TARGET OBS::libobs)
  target_link_libraries(gta-donation-hud PRIVATE OBS::libobs)
endif()

set_target_properties(gta-donation-hud PROPERTIES
  PREFIX ""
  OUTPUT_NAME "gta-donation-hud"
)
