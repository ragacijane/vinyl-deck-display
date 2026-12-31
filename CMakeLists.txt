cmake_minimum_required(VERSION 3.16)
project(hifi_amp_ui C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # for IntelliSense in VS Code
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------------- SDL2
find_package(SDL2 REQUIRED)

# ---------------------------------------------------------------- LVGL
# By default LVGL v9.2.2 is downloaded on the first configure (needs git).
# For an offline build: -DLVGL_DIR=/path/to/lvgl (a clone of tag v9.2.2).
set(LVGL_DIR "" CACHE PATH "Local LVGL source (optional)")
set(LV_CONF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/config/lv_conf.h" CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)

if(LVGL_DIR)
    add_subdirectory(${LVGL_DIR} ${CMAKE_BINARY_DIR}/lvgl EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(lvgl
        GIT_REPOSITORY https://github.com/lvgl/lvgl.git
        GIT_TAG        v9.2.2
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(lvgl)
endif()

# LVGL compiles its SDL driver inside the library, so it needs the SDL headers
if(TARGET SDL2::SDL2)
    target_link_libraries(lvgl PUBLIC SDL2::SDL2)
else()
    target_include_directories(lvgl PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(lvgl PUBLIC ${SDL2_LIBRARIES})
endif()

# ---------------------------------------------------------------- application
file(GLOB APP_SOURCES CONFIGURE_DEPENDS
    src/*.c src/ui/*.c src/app/*.c
    assets/fonts/*.c assets/images/*.c)

# Hardware abstraction: the simulator links the simulated implementation.
# For real hardware replace it with e.g. src/hal/amp_hal_esp32.c.
list(APPEND APP_SOURCES src/hal/amp_hal_sim.c)

add_executable(hifi_sim ${APP_SOURCES})
target_include_directories(hifi_sim PRIVATE src src/ui src/app src/hal assets)
target_link_libraries(hifi_sim PRIVATE lvgl m)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hifi_sim PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
