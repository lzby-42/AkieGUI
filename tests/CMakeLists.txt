cmake_minimum_required(VERSION 3.21)
project(akiegui_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
enable_testing()

set(AKIEGUI_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

set(AKIEGUI_LIB_SOURCES
    ${AKIEGUI_ROOT}/Core/Src/akiegui_core.c
    ${AKIEGUI_ROOT}/Core/Src/akiegui_memory.c
    ${AKIEGUI_ROOT}/Common/Src/akiegui_error.c
    ${AKIEGUI_ROOT}/Common/Src/akiegui_draw.c
    ${AKIEGUI_ROOT}/Common/Src/akiegui_touch.c
    ${AKIEGUI_ROOT}/Widget/akiegui_widget.c
    ${AKIEGUI_ROOT}/Widget/Button/akiegui_button.c
    ${AKIEGUI_ROOT}/Widget/Label/akiegui_label.c
    ${AKIEGUI_ROOT}/Widget/Image/akiegui_image.c
    ${AKIEGUI_ROOT}/Widget/Progress/akiegui_progress.c
    ${AKIEGUI_ROOT}/Fonts/akiegui_font_ascii.c
    ${AKIEGUI_ROOT}/Fonts/akiegui_font_chinese.c
)

set(AKIEGUI_INCLUDES
    ${AKIEGUI_ROOT}
    ${AKIEGUI_ROOT}/Core/Inc
    ${AKIEGUI_ROOT}/Common/Inc
    ${AKIEGUI_ROOT}/Widget
    ${AKIEGUI_ROOT}/Widget/Button
    ${AKIEGUI_ROOT}/Widget/Label
    ${AKIEGUI_ROOT}/Widget/Image
    ${AKIEGUI_ROOT}/Widget/Progress
    ${AKIEGUI_ROOT}/Fonts
    ${CMAKE_CURRENT_LIST_DIR}/host
)

function(akiegui_add_test name source)
    add_executable(${name} ${source} ${AKIEGUI_LIB_SOURCES})
    target_include_directories(${name} PRIVATE ${AKIEGUI_INCLUDES})
    if(MSVC)
        target_compile_options(${name} PRIVATE
            "/FI${CMAKE_CURRENT_LIST_DIR}/host/akiegui_host_port.h"
            /W3 /wd4100 /wd4018 /utf-8)
    else()
        target_compile_options(${name} PRIVATE
            -include ${CMAKE_CURRENT_LIST_DIR}/host/akiegui_host_port.h
            -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

akiegui_add_test(test_memory test_memory.c)
akiegui_add_test(test_error test_error.c)
akiegui_add_test(test_error_trace test_error.c)
target_compile_definitions(test_error_trace PRIVATE AKIEGUI_ERROR_TRACE=1)
akiegui_add_test(test_draw test_draw.c)
akiegui_add_test(test_zorder test_zorder.c)
akiegui_add_test(test_fb test_fb.c)
akiegui_add_test(test_fb_double test_fb_double.c)
target_compile_definitions(test_fb_double PRIVATE AKIEGUI_DOUBLE_BUFFER_MODE=1)

akiegui_add_test(test_config test_config.c)
akiegui_add_test(test_config_24 test_config.c)
target_compile_definitions(test_config_24 PRIVATE
    AKIEGUI_LCD_WIDTH=64
    AKIEGUI_LCD_HEIGHT=32
    AKIEGUI_LCD_BPP=24
    AKI_CONFIG_TEST_24BPP=1)

akiegui_add_test(test_config_override test_config.c)
target_compile_definitions(test_config_override PRIVATE
    AKIEGUI_LCD_WIDTH=128
    AKIEGUI_LCD_HEIGHT=64
    AKIEGUI_LCD_BPP=32
    AKI_CONFIG_TEST_OVERRIDE=1)

# 非法 BPP（如 8bpp）必须被配置层拒绝：编译失败才算通过（Issue 0004）
if(MSVC)
    add_test(NAME config_invalid_bpp_rejected
        COMMAND ${CMAKE_C_COMPILER} /nologo /std:c11 /DAKIEGUI_LCD_BPP=8
                /I${AKIEGUI_ROOT}
                /c ${CMAKE_CURRENT_LIST_DIR}/config_24_probe.c
                /Fo${CMAKE_CURRENT_BINARY_DIR}/config_invalid_bpp_probe.obj)
else()
    add_test(NAME config_invalid_bpp_rejected
        COMMAND ${CMAKE_C_COMPILER} -std=c11 -DAKIEGUI_LCD_BPP=8
                -I${AKIEGUI_ROOT}
                -c ${CMAKE_CURRENT_LIST_DIR}/config_24_probe.c
                -o ${CMAKE_CURRENT_BINARY_DIR}/config_invalid_bpp_probe.o)
endif()
set_tests_properties(config_invalid_bpp_rejected PROPERTIES
    PASS_REGULAR_EXPRESSION "AKIEGUI_LCD_BPP")
