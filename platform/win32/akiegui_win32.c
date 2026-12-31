/* ============= akiegui_win32.c ============= */
/*
 * AkieGUI Win32 宿主后端
 *
 * 渲染路径：
 *   AkieGUI RGB565/ARGB8888 帧缓冲
 *     -> BGRA 画布
 *     -> GDI StretchDIBits
 *
 * 输入路径：
 *   Win32 鼠标消息 -> 客户区坐标映射到帧缓冲坐标
 *     -> akiegui_touch_feed()
 *     -> AkieGUI_ProcessTouch()
 */
#include <windows.h>
#include <windowsx.h>

#include "akiegui.h"
#include "akiegui_touch.h"
#include "akiegui_win32.h"

#include <stdlib.h>
#include <string.h>

#define AKIEGUI_WIN32_CLASS "AkieGUIWin32Window"
#define AKIEGUI_WIN32_TIMER_TICK  1
#define AKIEGUI_WIN32_TIMER_CLOSE 2

static HINSTANCE g_instance = NULL;
static HWND g_hwnd = NULL;
static const char *g_title = "AkieGUI Win32";
static int g_scale = 2;
static int g_auto_close_ms = 0;
static void (*g_tick)(void) = NULL;

static uint8_t *g_canvas = NULL;
static int g_canvas_w = 0;
static int g_canvas_h = 0;

static int g_touch_dirty = 0;
static int g_cleaned = 0;

/* ---------- 帧缓冲 -> BGRA 画布 ---------- */

static inline void canvas_store_pixel(uint8_t *dst, akiegui_color_t color) {
#if AKIEGUI_LCD_BPP == 16
    uint8_t r5 = (uint8_t)((color >> 11) & 0x1Fu);
    uint8_t g6 = (uint8_t)((color >> 5) & 0x3Fu);
    uint8_t b5 = (uint8_t)(color & 0x1Fu);

    dst[0] = (uint8_t)((b5 << 3) | (b5 >> 2));  /* B */
    dst[1] = (uint8_t)((g6 << 2) | (g6 >> 4));  /* G */
    dst[2] = (uint8_t)((r5 << 3) | (r5 >> 2));  /* R */
    dst[3] = 0xFF;
#elif AKIEGUI_LCD_BPP == 24
    dst[0] = (uint8_t)(color & 0xFFu);
    dst[1] = (uint8_t)((color >> 8) & 0xFFu);
    dst[2] = (uint8_t)((color >> 16) & 0xFFu);
    dst[3] = 0xFF;
#elif AKIEGUI_LCD_BPP == 32
    dst[0] = (uint8_t)(color & 0xFF);
    dst[1] = (uint8_t)((color >> 8) & 0xFF);
    dst[2] = (uint8_t)((color >> 16) & 0xFF);
    dst[3] = (uint8_t)((color >> 24) & 0xFF);
#else
#error "Win32 backend supports AKIEGUI_LCD_BPP 16, 24, or 32"
#endif
}

static int canvas_init(void) {
    g_canvas_w = (int)g_akiegui.fb_width;
    g_canvas_h = (int)g_akiegui.fb_height;
    if (g_canvas_w <= 0 || g_canvas_h <= 0) {
        return -1;
    }

    size_t bytes = (size_t)g_canvas_w * (size_t)g_canvas_h * 4u;
    g_canvas = (uint8_t *)calloc(1, bytes);
    if (!g_canvas) {
        g_canvas_w = 0;
        g_canvas_h = 0;
        return -2;
    }
    return 0;
}

static void canvas_deinit(void) {
    free(g_canvas);
    g_canvas = NULL;
    g_canvas_w = 0;
    g_canvas_h = 0;
}

static void canvas_send_frame(uint8_t *data) {
    if (!g_canvas || !data) {
        return;
    }

    const size_t count = (size_t)g_canvas_w * (size_t)g_canvas_h;
    uint8_t *dst = g_canvas;

#if AKIEGUI_LCD_BPP == 16
    const uint16_t *src = (const uint16_t *)data;
    for (size_t i = 0; i < count; ++i) {
        canvas_store_pixel(dst, src[i]);
        dst += 4;
    }
#elif AKIEGUI_LCD_BPP == 24
    const uint8_t *src = data;
    for (size_t i = 0; i < count; ++i) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = 0xFF;
        src += 3;
        dst += 4;
    }
#elif AKIEGUI_LCD_BPP == 32
    const uint32_t *src = (const uint32_t *)data;
    for (size_t i = 0; i < count; ++i) {
        canvas_store_pixel(dst, src[i]);
        dst += 4;
    }
#endif
}

static void canvas_send_region(uint16_t x, uint16_t y,
                               uint16_t w, uint16_t h, uint8_t *data) {
    if (!g_canvas || !data || w == 0 || h == 0) {
        return;
    }
    if (x >= (uint16_t)g_canvas_w || y >= (uint16_t)g_canvas_h) {
        return;
    }
    if ((uint32_t)x + w > (uint32_t)g_canvas_w) {
        w = (uint16_t)(g_canvas_w - x);
    }
    if ((uint32_t)y + h > (uint32_t)g_canvas_h) {
        h = (uint16_t)(g_canvas_h - y);
    }

    const uint32_t src_stride = g_akiegui.fb_width;        /* 像素 */
    const uint32_t dst_stride = (uint32_t)g_canvas_w * 4u; /* 字节 */

#if AKIEGUI_LCD_BPP == 16
    const uint16_t *src = (const uint16_t *)data;
    for (uint16_t row = 0; row < h; ++row) {
        const uint16_t *src_row = src + (size_t)row * src_stride;
        uint8_t *dst_row = g_canvas + (size_t)(y + row) * dst_stride + (size_t)x * 4u;
        for (uint16_t col = 0; col < w; ++col) {
            canvas_store_pixel(dst_row + (size_t)col * 4u, src_row[col]);
        }
    }
#elif AKIEGUI_LCD_BPP == 24
    for (uint16_t row = 0; row < h; ++row) {
        const uint8_t *src_row = data + (size_t)row * src_stride * 3u;
        uint8_t *dst_row = g_canvas + (size_t)(y + row) * dst_stride + (size_t)x * 4u;
        for (uint16_t col = 0; col < w; ++col) {
            dst_row[(size_t)col * 4u + 0u] = src_row[(size_t)col * 3u + 0u];
            dst_row[(size_t)col * 4u + 1u] = src_row[(size_t)col * 3u + 1u];
            dst_row[(size_t)col * 4u + 2u] = src_row[(size_t)col * 3u + 2u];
            dst_row[(size_t)col * 4u + 3u] = 0xFF;
        }
    }
#elif AKIEGUI_LCD_BPP == 32
    const uint32_t *src = (const uint32_t *)data;
    for (uint16_t row = 0; row < h; ++row) {
        const uint32_t *src_row = src + (size_t)row * src_stride;
        uint8_t *dst_row = g_canvas + (size_t)(y + row) * dst_stride + (size_t)x * 4u;
        for (uint16_t col = 0; col < w; ++col) {
            canvas_store_pixel(dst_row + (size_t)col * 4u, src_row[col]);
        }
    }
#endif
}

/* ---------- 显示区域计算 ---------- */

typedef struct {
    int x;
    int y;
    int w;
    int h;
    int scale;
} Win32Viewport;

static int get_viewport(Win32Viewport *vp) {
    if (!vp || !g_hwnd || g_canvas_w <= 0 || g_canvas_h <= 0) {
        return 0;
    }

    RECT rc;
    GetClientRect(g_hwnd, &rc);
    const int cw = rc.right - rc.left;
    const int ch = rc.bottom - rc.top;
    if (cw <= 0 || ch <= 0) {
        return 0;
    }

    int scale = cw / g_canvas_w;
    const int scale_y = ch / g_canvas_h;
    if (scale_y < scale) scale = scale_y;
    if (scale < 1) scale = 1;

    vp->scale = scale;
    vp->w = g_canvas_w * scale;
    vp->h = g_canvas_h * scale;
    vp->x = (cw - vp->w) / 2;
    vp->y = (ch - vp->h) / 2;
    return 1;
}

static void paint(HDC hdc) {
    RECT rc;
    GetClientRect(g_hwnd, &rc);

    HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
    Win32Viewport vp;
    if (!g_canvas || !get_viewport(&vp)) {
        FillRect(hdc, &rc, black);
        return;
    }

    /* 仅填充画布外围黑边，绝不在画布区域先涂黑再贴图，彻底消除局部刷新闪烁 */
    if (vp.y > rc.top) {
        RECT top_bar = {rc.left, rc.top, rc.right, vp.y};
        FillRect(hdc, &top_bar, black);
    }
    if (vp.y + vp.h < rc.bottom) {
        RECT bot_bar = {rc.left, vp.y + vp.h, rc.right, rc.bottom};
        FillRect(hdc, &bot_bar, black);
    }
    if (vp.x > rc.left) {
        RECT left_bar = {rc.left, vp.y, vp.x, vp.y + vp.h};
        FillRect(hdc, &left_bar, black);
    }
    if (vp.x + vp.w < rc.right) {
        RECT right_bar = {vp.x + vp.w, vp.y, rc.right, vp.y + vp.h};
        FillRect(hdc, &right_bar, black);
    }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = g_canvas_w;
    bmi.bmiHeader.biHeight = -g_canvas_h;   /* 自上而下 */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    bmi.bmiHeader.biSizeImage = (DWORD)g_canvas_w * (DWORD)g_canvas_h * 4u;

    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc,
                  vp.x, vp.y, vp.w, vp.h,
                  0, 0, g_canvas_w, g_canvas_h,
                  g_canvas, &bmi, DIB_RGB_COLORS, SRCCOPY);
}

/* ---------- 鼠标 -> 触摸 ---------- */

static void feed_mouse(LPARAM lp, int pressed) {
    const int mx = GET_X_LPARAM(lp);
    const int my = GET_Y_LPARAM(lp);

    Win32Viewport vp;
    if (!get_viewport(&vp) ||
        mx < vp.x || my < vp.y ||
        mx >= vp.x + vp.w || my >= vp.y + vp.h) {
        akiegui_touch_feed(0, 0, 0);
        g_touch_dirty = 1;
        return;
    }

    const int fx = (mx - vp.x) / vp.scale;
    const int fy = (my - vp.y) / vp.scale;
    akiegui_touch_feed((uint16_t)fx, (uint16_t)fy, (uint8_t)(pressed ? 1 : 0));
    g_touch_dirty = 1;
}

static void release_touch(void) {
    akiegui_touch_feed(0, 0, 0);
    g_touch_dirty = 1;
}

/* ---------- 窗口消息 ---------- */

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_SIZE:
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lparam;
        if (g_canvas_w > 0 && g_canvas_h > 0) {
            RECT rc = {0, 0, g_canvas_w, g_canvas_h};
            AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
            mmi->ptMinTrackSize.x = rc.right - rc.left;
            mmi->ptMinTrackSize.y = rc.bottom - rc.top;
        }
        return 0;
    }

    case WM_MOUSEMOVE:
        feed_mouse(lparam, (wparam & MK_LBUTTON) ? 1 : 0);
        return 0;

    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        SetCapture(hwnd);
        feed_mouse(lparam, 1);
        return 0;

    case WM_LBUTTONUP:
        feed_mouse(lparam, 0);
        if (GetCapture() == hwnd) {
            ReleaseCapture();
        }
        return 0;

    case WM_CAPTURECHANGED:
        if ((HWND)lparam != hwnd) {
            release_touch();
        }
        return 0;

    case WM_KILLFOCUS:
        release_touch();
        return 0;

    case WM_KEYDOWN:
        if (wparam == VK_ESCAPE) {
            PostMessageA(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;

    case WM_TIMER:
        if (wparam == AKIEGUI_WIN32_TIMER_TICK) {
            if (g_tick) g_tick();
        } else if (wparam == AKIEGUI_WIN32_TIMER_CLOSE) {
            PostMessageA(hwnd, WM_CLOSE, 0, 0);
        }
        return 0;

    case WM_CLOSE:
        if (!g_cleaned) {
            g_cleaned = 1;
            KillTimer(hwnd, AKIEGUI_WIN32_TIMER_TICK);
            KillTimer(hwnd, AKIEGUI_WIN32_TIMER_CLOSE);
            AkieGUI_Exit();
            canvas_deinit();
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        g_hwnd = NULL;
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcA(hwnd, msg, wparam, lparam);
    }
}

/* ---------- 公共 API ---------- */

int AkieGUI_Win32_Init(HINSTANCE instance, const char *title, int scale) {
    if (!instance) {
        return -1;
    }
    g_instance = instance;
    g_title = title ? title : "AkieGUI Win32";
    g_scale = (scale > 0) ? scale : 2;
    g_cleaned = 0;
    g_touch_dirty = 0;

    if (canvas_init() != 0) {
        return -2;
    }
    return 0;
}

void AkieGUI_Win32_SetTick(void (*tick)(void)) {
    g_tick = tick;
}

void AkieGUI_Win32_SetAutoClose(int milliseconds) {
    g_auto_close_ms = (milliseconds > 0) ? milliseconds : 0;
}

HWND AkieGUI_Win32_GetHwnd(void) {
    return g_hwnd;
}

void AkieGUI_Win32_RequestClose(void) {
    if (g_hwnd) {
        PostMessageA(g_hwnd, WM_CLOSE, 0, 0);
    }
}

void AkieGUI_Win32_SendFrame(uint8_t *data, uint32_t len) {
    (void)len;
    if (!data) return;

    canvas_send_frame(data);
    if (g_hwnd) {
        InvalidateRect(g_hwnd, NULL, FALSE);
    }
}

void AkieGUI_Win32_SendRegion(uint16_t x, uint16_t y,
                              uint16_t w, uint16_t h, uint8_t *data) {
    if (!data || w == 0 || h == 0) return;

    canvas_send_region(x, y, w, h, data);

    if (!g_hwnd) return;

    Win32Viewport vp;
    if (!get_viewport(&vp)) return;

    RECT r;
    r.left = vp.x + (int)x * vp.scale;
    r.top = vp.y + (int)y * vp.scale;
    r.right = vp.x + ((int)x + (int)w) * vp.scale;
    r.bottom = vp.y + ((int)y + (int)h) * vp.scale;
    InvalidateRect(g_hwnd, &r, FALSE);
}

int AkieGUI_Win32_Run(void) {
    if (!g_canvas || !g_instance) {
        return -2;
    }

    SetProcessDPIAware();

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = AKIEGUI_WIN32_CLASS;

    if (!RegisterClassA(&wc)) {
        return -3;
    }

    RECT rc = {0, 0, g_canvas_w * g_scale, g_canvas_h * g_scale};
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    g_hwnd = CreateWindowExA(
        0, AKIEGUI_WIN32_CLASS, g_title,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        NULL, NULL, g_instance, NULL);

    if (!g_hwnd) {
        UnregisterClassA(AKIEGUI_WIN32_CLASS, g_instance);
        return -4;
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);

    SetTimer(g_hwnd, AKIEGUI_WIN32_TIMER_TICK, 50, NULL);
    if (g_auto_close_ms > 0) {
        SetTimer(g_hwnd, AKIEGUI_WIN32_TIMER_CLOSE, (UINT)g_auto_close_ms, NULL);
    }

    MSG msg;
    int get_ret = 0;
    while ((get_ret = GetMessageA(&msg, NULL, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);

        if (g_touch_dirty && g_hwnd && !g_cleaned) {
            g_touch_dirty = 0;
            AkieGUI_ProcessTouch();
        }
    }

    if (g_hwnd) {
        KillTimer(g_hwnd, AKIEGUI_WIN32_TIMER_TICK);
        KillTimer(g_hwnd, AKIEGUI_WIN32_TIMER_CLOSE);
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
    if (!g_cleaned) {
        g_cleaned = 1;
        AkieGUI_Exit();
        canvas_deinit();
    }
    UnregisterClassA(AKIEGUI_WIN32_CLASS, g_instance);

    return (get_ret < 0) ? 1 : (int)msg.wParam;
}

void AkieGUI_Win32_Deinit(void) {
    if (g_hwnd) {
        KillTimer(g_hwnd, AKIEGUI_WIN32_TIMER_TICK);
        KillTimer(g_hwnd, AKIEGUI_WIN32_TIMER_CLOSE);
        DestroyWindow(g_hwnd);
        g_hwnd = NULL;
    }
    canvas_deinit();
}
