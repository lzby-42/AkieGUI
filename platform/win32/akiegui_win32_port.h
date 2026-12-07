/* ============= akiegui_win32_port.h ============= */
/*
 * AkieGUI Win32 端口
 *
 * Windows 桌面是单线程消息循环，没有中断需要屏蔽；
 * 这里把 akiegui_port.h 的临界区原语退化为空操作。
 */
#ifndef AKIEGUI_WIN32_PORT_H
#define AKIEGUI_WIN32_PORT_H

#define AkieGUI_GET_PRIMASK()   0u
#define AkieGUI_SET_PRIMASK(x)  ((void)(x))
#define AkieGUI_DISABLE_IRQ()   ((void)0)
#define AkieGUI_ENABLE_IRQ()    ((void)0)

#ifndef AkieGUI_HALT
#include <stdlib.h>
#define AkieGUI_HALT() exit(1)
#endif

#endif /* AKIEGUI_WIN32_PORT_H */
