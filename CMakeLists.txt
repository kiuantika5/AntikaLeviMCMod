cmake_minimum_required(VERSION 3.22)
project(AntikaLeviMCMod LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

include(FetchContent)

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)

if(NOT TARGET nlohmann_json)
    FetchContent_Declare(
        json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(json)
endif()

if(NOT TARGET nlohmann_json::nlohmann_json AND TARGET nlohmann_json)
    add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)
endif()

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
)
FetchContent_MakeAvailable(imgui)

FetchContent_Declare(
    shadowhook
    GIT_REPOSITORY https://github.com/bytedance/android-inline-hook.git
    GIT_TAG main
)
FetchContent_GetProperties(shadowhook)
if(NOT shadowhook_POPULATED)
    FetchContent_Populate(shadowhook)
    add_subdirectory(${shadowhook_SOURCE_DIR}/shadowhook/src/main/cpp ${shadowhook_BINARY_DIR})
endif()

if(TARGET shadowhook)
    target_compile_options(shadowhook PRIVATE
        -Wno-error
        -Wno-declaration-after-statement
        -Wno-unsafe-buffer-usage
    )
    target_link_options(shadowhook PRIVATE
        -Wl,--undefined-version
    )
endif()

find_library(LOG_LIB log)
find_library(EGL_LIB EGL)
find_library(GLES_LIB GLESv3)
find_library(ANDROID_LIB android)

add_library(AntikaLeviMCMod SHARED
    src/MyMod.cpp
    src/ModMenu.cpp
    src/WebDisplay.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(AntikaLeviMCMod PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${shadowhook_SOURCE_DIR}/shadowhook/src/main/cpp/include
)

target_link_libraries(AntikaLeviMCMod PRIVATE
    ${LOG_LIB}
    ${EGL_LIB}
    ${GLES_LIB}
    ${ANDROID_LIB}
    nlohmann_json::nlohmann_json
    shadowhook
)
