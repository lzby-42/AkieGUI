cmake_minimum_required(VERSION 3.21)
project(akiegui_win32 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(AKIEGUI_ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)

# 支持 MSVC 与 MinGW-w64 / Clang

add_executable(akiegui_win32_demo WIN32
    main_win32.c
    akiegui_win32.c
    akiegui_win32_memory.c

    ${AKIEGUI_ROOT}/Core/Src/akiegui_core.c
    ${AKIEGUI_ROOT}/Common/Src/akiegui_error.c
    ${AKIEGUI_ROOT}/Common/Src/akiegui_draw.c
    ${AKIEGUI_ROOT}/Common/Src/akiegui_touch.c
    ${AKIEGUI_ROOT}/Widget/akiegui_widget.c
    ${AKIEGUI_ROOT}/Widget/Button/akiegui_button.c
    ${AKIEGUI_ROOT}/Widget/Label/akiegui_label.c
    ${AKIEGUI_ROOT}/Widget/Image/akiegui_image.c
    ${AKIEGUI_ROOT}/Widget/Progress/akiegui_progress.c
    ${AKIEGUI_ROOT}/Fonts/akiegui_font_ascii.c
)

target_include_directories(akiegui_win32_demo PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${AKIEGUI_ROOT}
    ${AKIEGUI_ROOT}/Core/Inc
    ${AKIEGUI_ROOT}/Common/Inc
    ${AKIEGUI_ROOT}/Widget
    ${AKIEGUI_ROOT}/Widget/Button
    ${AKIEGUI_ROOT}/Widget/Label
    ${AKIEGUI_ROOT}/Widget/Image
    ${AKIEGUI_ROOT}/Widget/Progress
    ${AKIEGUI_ROOT}/Fonts
)

target_compile_definitions(akiegui_win32_demo PRIVATE
    WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(akiegui_win32_demo PRIVATE
        "/FI${CMAKE_CURRENT_LIST_DIR}/akiegui_win32_port.h"
        /W3 /wd4100 /wd4018 /utf-8
    )
    target_compile_definitions(akiegui_win32_demo PRIVATE
        _CRT_SECURE_NO_WARNINGS
    )
else()
    target_compile_options(akiegui_win32_demo PRIVATE
        -include ${CMAKE_CURRENT_LIST_DIR}/akiegui_win32_port.h
        -Wall
        -Wextra
        -Wno-unused-parameter
        -Wno-sign-compare
    )
endif()

target_link_libraries(akiegui_win32_demo PRIVATE
    user32
    gdi32
)
