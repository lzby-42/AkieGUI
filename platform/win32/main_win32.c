/* ============= main_win32.c ============= */
/*
 * AkieGUI Win32 窗口示例
 *
 * 与 BMP 示例共用同一套控件逻辑，区别是：
 *   - Commit 的帧直接进入 Win32 窗口
 *   - 鼠标左键/拖动通过 akiegui_touch_feed() 驱动控件
 *   - 关闭窗口走 AkieGUI_Exit()，正常释放资源
 */
#include <windows.h>

#include "akiegui.h"
#include "akiegui_draw.h"
#include "akiegui_win32.h"

#include <string.h>

#define AKI_RGB(v) akiegui_argb888_to_native((uint32_t)(v))
#define RGB888(v)  ((uint32_t)(v))

static _Alignas(32) uint8_t g_win32_mem_pool[512u * 1024u];
static uint8_t g_demo_pixels[64 * 64 * 4];

static AkieGUI_Widget_T *g_progress = NULL;
static AkieGUI_Widget_T *g_status = NULL;
static int g_running = 0;
static int g_progress_value = 35;

static void build_demo_image(void) {
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            uint8_t *p = &g_demo_pixels[((size_t)y * 64 + (size_t)x) * 4];
            p[0] = 0xFF;                              /* A */
            p[1] = (uint8_t)(32 + x * 3);             /* R */
            p[2] = (uint8_t)(32 + y * 3);             /* G */
            p[3] = (uint8_t)(255 - (x + y));          /* B */
        }
    }
}

static void draw_chrome(void *fb, uint16_t clip_x, uint16_t clip_y,
                        uint16_t clip_w, uint16_t clip_h) {
    const uint16_t w = (uint16_t)g_akiegui.fb_width;
    const uint16_t h = (uint16_t)g_akiegui.fb_height;
    (void)clip_x; (void)clip_y; (void)clip_w; (void)clip_h;

    akiegui_draw_rect(fb, 0, 0, w, h, AKI_RGB(0xFF0B0F14));
    akiegui_draw_rect(fb, 0, 0, w, 40, AKI_RGB(0xFF111C2E));
    akiegui_draw_rect(fb, 0, 40, w, 2, AKI_RGB(0xFF00B0FF));

    akiegui_draw_rect(fb, 8, 48, 304, 120, AKI_RGB(0xFF16202C));
    akiegui_draw_rect(fb, 8, 168, 304, 48, AKI_RGB(0xFF16202C));
    akiegui_draw_rect(fb, 15, 59, 66, 66, AKI_RGB(0xFF00B0FF));

    akiegui_draw_string(fb, 10, 5, "AkieGUI", AKI_RGB(0xFFFFFFFF), 0, 1, &ASCII_15x30);
    akiegui_draw_string(fb, 128, 12, "Win32 / GDI", AKI_RGB(0xFF00B0FF), 0, 1, &ASCII_10x20);
    akiegui_draw_string(fb, 8, 220, "Mouse: click / drag   ESC: exit",
                        AKI_RGB(0xFF78909C), 0, 1, &ASCII_8x16);
}

static void set_status(const char *text) {
    if (!g_status) return;
    AkieGUI_Label_SetText(g_status, text);
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void on_start(AkieGUI_Widget_T *widget) {
    (void)widget;
    g_running = 1;
    set_status("Running");
}

static void on_pause(AkieGUI_Widget_T *widget) {
    (void)widget;
    g_running = 0;
    set_status("Paused");
}

static void on_exit(AkieGUI_Widget_T *widget) {
    (void)widget;
    AkieGUI_Win32_RequestClose();
}

static void demo_tick(void) {
    if (!g_running || !g_progress) return;

    g_progress_value++;
    if (g_progress_value > 100) g_progress_value = 0;

    AkieGUI_Progress_SetValue(g_progress, (uint16_t)g_progress_value);
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void build_widgets(void) {
    static AkieGUI_Image_Info_T img_info = {
        64, 64, g_demo_pixels, (uint32_t)sizeof(g_demo_pixels)
    };

    AkieGUI_Widget_T *img = AkieGUI_Image_Create(16, 60, 64, 64, &img_info);
    AkieGUI_Widget_Add(img);

    AkieGUI_Widget_Add(AkieGUI_Label_Create(
        92, 60, "AkieGUI Win32", RGB888(0xFFFFFFFF), AKIEGUI_TRANSP, &ASCII_10x20));

    g_status = AkieGUI_Label_Create(
        92, 88, "Ready", RGB888(0xFFB0BEC5), AKIEGUI_TRANSP, &ASCII_8x16);
    AkieGUI_Widget_Add(g_status);

    AkieGUI_Widget_Add(AkieGUI_Label_Create(
        92, 112, "320 x 240  RGB565", RGB888(0xFFB0BEC5), AKIEGUI_TRANSP, &ASCII_8x16));

    AkieGUI_Widget_T *start = AkieGUI_Button_Create(
        16, 136, 88, 28, "Start",
        RGB888(0xFFFFFFFF), RGB888(0xFF2962FF), RGB888(0xFF0039CB));
    start->on_click = on_start;
    AkieGUI_Widget_Add(start);

    AkieGUI_Widget_T *pause = AkieGUI_Button_Create(
        116, 136, 88, 28, "Pause",
        RGB888(0xFFFFFFFF), RGB888(0xFF00C853), RGB888(0xFF009624));
    pause->on_click = on_pause;
    AkieGUI_Widget_Add(pause);

    AkieGUI_Widget_T *exit_btn = AkieGUI_Button_Create(
        216, 136, 88, 28, "Exit",
        RGB888(0xFFFFFFFF), RGB888(0xFFFB8C00), RGB888(0xFFC56000));
    exit_btn->on_click = on_exit;
    AkieGUI_Widget_Add(exit_btn);

    g_progress = AkieGUI_Progress_Create(
        16, 176, 288, 20, 100,
        RGB888(0xFF0B0F14), RGB888(0xFF00C853));
    AkieGUI_Progress_SetValue(g_progress, (uint16_t)g_progress_value);
    AkieGUI_Progress_ShowPercent(g_progress, 1, &ASCII_8x16, RGB888(0xFFFFFFFF));
    AkieGUI_Widget_Add(g_progress);
}

static void on_exit_handler(void *user) {
    (void)user;
    OutputDebugStringA("AkieGUI: normal exit\n");
}

static void on_error_handler(const AkieGUI_ErrorInfo *info, void *user) {
    (void)user;
    char buf[160];
    wsprintfA(buf, "AkieGUI error: code=%d ctx=%d fatal=%d\n",
              (int)info->code, (int)info->ctx, (int)info->fatal);
    OutputDebugStringA(buf);

    /* 任务上下文的终止性错误可以给用户一个提示；FAULT 上下文不要弹 UI */
    if (info->fatal && info->ctx == AKIEGUI_ERR_CTX_TASK) {
        MessageBoxA(NULL, buf, "AkieGUI Error", MB_OK | MB_ICONERROR);
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                   LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)nCmdShow;

    AkieGUI_SetExitHandler(on_exit_handler, NULL);
    AkieGUI_SetErrorHandler(on_error_handler, NULL);

    if (AkieGUI_MemInit(g_win32_mem_pool, sizeof(g_win32_mem_pool)) != 0) {
        return 1;
    }
    if (AkieGUI_FBInit() != 0) {
        return 2;
    }
    if (AkieGUI_Win32_Init(hInstance, "AkieGUI - Win32", 2) != 0) {
        AkieGUI_Exit();
        return 3;
    }

    g_akiegui.send_frame = AkieGUI_Win32_SendFrame;
    g_akiegui.send_region = AkieGUI_Win32_SendRegion;

    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetBackgroundDrawer(draw_chrome);
    memset(AkieGUI_GetDrawFB(), 0, g_akiegui.fb_size);

    build_demo_image();
    build_widgets();

    /* 首帧先画到画布，窗口创建后直接显示 */
    AkieGUI_Widget_RedrawAll();

    AkieGUI_Win32_SetTick(demo_tick);
    if (lpCmdLine && strstr(lpCmdLine, "--smoke")) {
        AkieGUI_Win32_SetAutoClose(1000);
    }

    const int rc = AkieGUI_Win32_Run();
    return rc;
}
