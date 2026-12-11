cmake_minimum_required(VERSION 3.22)
project(AntikaLeviMCMod LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_library(LOG_LIB log)

add_library(AntikaLeviMCMod SHARED
    src/MyMod.cpp
)

target_include_directories(AntikaLeviMCMod PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(AntikaLeviMCMod PRIVATE
    ${LOG_LIB}
)
