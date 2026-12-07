/* ============= akiegui_win32.h ============= */
/*
 * AkieGUI Win32 宿主后端
 *
 * 负责：
 *   - 创建 Win32 窗口
 *   - 把 RGB565/ARGB8888 帧缓冲转成 BGRA 画布并用 GDI 显示
 *   - 鼠标按键/移动注入 AkieGUI 触摸状态
 *   - 窗口缩放、居中、WM_CLOSE 正常退出
 */
#ifndef AKIEGUI_WIN32_H
#define AKIEGUI_WIN32_H

#include <windows.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化画布和窗口配置；必须在 AkieGUI_FBInit() 之后调用。
 * scale 是初始客户端缩放倍数，<=0 时默认 2。
 * 返回 0 成功，负数失败。 */
int AkieGUI_Win32_Init(HINSTANCE instance, const char *title, int scale);

/* 注册每个定时器周期的回调（50ms），可为 NULL。 */
void AkieGUI_Win32_SetTick(void (*tick)(void));

/* 自动关闭毫秒数；用于 --smoke 冒烟测试。0 表示关闭该功能。 */
void AkieGUI_Win32_SetAutoClose(int milliseconds);

/* 创建窗口并进入消息循环；返回进程退出码。 */
int AkieGUI_Win32_Run(void);

/* 请求正常关闭窗口（线程内任意位置可调用）。 */
void AkieGUI_Win32_RequestClose(void);

/* 当前窗口句柄，窗口创建前为 NULL。 */
HWND AkieGUI_Win32_GetHwnd(void);

/* 注册给 g_akiegui 的整帧/区域回调。 */
void AkieGUI_Win32_SendFrame(uint8_t *data, uint32_t len);
void AkieGUI_Win32_SendRegion(uint16_t x, uint16_t y,
                              uint16_t w, uint16_t h, uint8_t *data);

/* 释放画布/窗口资源；Run 正常退出时会调用，初始化失败后可手动调用。 */
void AkieGUI_Win32_Deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* AKIEGUI_WIN32_H */
