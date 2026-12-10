/* 主机测试端口：把 MCU 的中断临界区退化为空操作。
 * 通过 -include 在 akiegui_port.h 之前注入（GCC/Clang）。 */
#ifndef AKIEGUI_HOST_PORT_H
#define AKIEGUI_HOST_PORT_H

#include <stdlib.h>

#define AkieGUI_GET_PRIMASK()   0u
#define AkieGUI_SET_PRIMASK(x)  ((void)(x))
#define AkieGUI_DISABLE_IRQ()   ((void)0)
#define AkieGUI_ENABLE_IRQ()    ((void)0)

/* 主机测试里 fatal 直接 abort，让 CTest 明确失败而不是静默退出 */
#ifndef AkieGUI_HALT
#define AkieGUI_HALT() abort()
#endif

#endif /* AKIEGUI_HOST_PORT_H */
