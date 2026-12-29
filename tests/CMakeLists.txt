cmake_minimum_required(VERSION 3.21)
project(akiegui_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
enable_testing()

set(AKIEGUI_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
include("${AKIEGUI_ROOT}/cmake/AkieGUISources.cmake")

set(AKIEGUI_INCLUDES
    ${AKIEGUI_INCLUDE_DIRS}
    "${CMAKE_CURRENT_LIST_DIR}/host"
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
akiegui_add_test(test_draw test_draw.c)
akiegui_add_test(test_zorder test_zorder.c)
akiegui_add_test(test_fb test_fb.c)
akiegui_add_test(test_fb_double test_fb_double.c)
target_compile_definitions(test_fb_double PRIVATE AkieGUI_DOUBLE_BUFFER_MODE=1)

akiegui_add_test(test_config test_config.c)
akiegui_add_test(test_config_override test_config.c)
target_compile_definitions(test_config_override PRIVATE
    AkieGUI_LCD_WIDTH=128
    AkieGUI_LCD_HEIGHT=64
    AkieGUI_LCD_BPP=32
    AKI_CONFIG_TEST_OVERRIDE=1)

# 24bpp 必须被配置层拒绝：编译失败才算通过（Issue 0004）
if(MSVC)
    add_test(NAME config_24_rejected
        COMMAND ${CMAKE_C_COMPILER} /nologo /std:c11 /DAkieGUI_LCD_BPP=24
                /I${AKIEGUI_ROOT}
                /c ${CMAKE_CURRENT_LIST_DIR}/config_24_probe.c
                /Fo${CMAKE_CURRENT_BINARY_DIR}/config_24_probe.obj)
else()
    add_test(NAME config_24_rejected
        COMMAND ${CMAKE_C_COMPILER} -std=c11 -DAkieGUI_LCD_BPP=24
                -I${AKIEGUI_ROOT}
                -c ${CMAKE_CURRENT_LIST_DIR}/config_24_probe.c
                -o ${CMAKE_CURRENT_BINARY_DIR}/config_24_probe.o)
endif()
set_tests_properties(config_24_rejected PROPERTIES
    PASS_REGULAR_EXPRESSION "AkieGUI_LCD_BPP")
