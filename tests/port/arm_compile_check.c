/* 移植层编译检查（Issue 0003）：
 * 用 arm-none-eabi-gcc 针对 Cortex-M0/M4/M33 编译本文件，验证不再依赖
 * 任何厂商头文件（旧实现会 #include "stm32h7xx.h" 而失败）。
 *
 *   arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os \
 *       -I<repo> -I<repo>/Core/Inc -I<repo>/Common/Inc -I<repo>/Widget ... \
 *       -c tests/port/arm_compile_check.c -o build-tests/port_check.o
 */
#include "akiegui.h"

static volatile uint32_t g_port_sink;

int akiegui_port_compile_check(void) {
    uint32_t saved;
    AkieGUI_ENTER_CRITICAL(saved);
    g_port_sink = AkieGUI_GET_PRIMASK();
    AkieGUI_EXIT_CRITICAL(saved);
    return (int)g_port_sink;
}
