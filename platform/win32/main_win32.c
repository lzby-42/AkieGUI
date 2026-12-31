/* ============= main_win32.c ============= */
/*
 * AkieGUI Win32 完整交互示例（2D_pantform 上位机风格）
 *
 * 一次展示全部 5 个新控件 + DWM Z 序局部合成：
 *   - Panel       ：顶部状态栏 + 左侧控制卡片
 *   - Badge       ：连接状态圆点 + Motion 胶囊徽标
 *   - NumberInput ：目标 X / 速度 V 纯整数定点步进框（点击 [-] / [+] 即时联动）
 *   - Table       ：节点性能监控表（单元格局部刷新，无变化早退）
 *   - Canvas      ：右上 XY 视图（点击直接设目标点、工作圆、机械臂、蓝虚线）
 *                   右下双通道实时曲线（AkieGUI_Canvas_DrawSeries）
 */
#include <windows.h>

#include "akiegui.h"
#include "akiegui_draw.h"
#include "akiegui_win32.h"

#include <stdio.h>
#include <string.h>

#define AKI_RGB(v) akiegui_argb888_to_native((uint32_t)(v))
#define ARGB(v)    ((uint32_t)(v))

/* 静态内存池（512 KiB，32 字节对齐） */
static _Alignas(32) uint8_t g_mem_pool[512u * 1024u];

/* 控件句柄 */
static AkieGUI_Widget_T *g_ws_dot       = NULL;
static AkieGUI_Widget_T *g_motion_badge = NULL;
static AkieGUI_Widget_T *g_num_x        = NULL;
static AkieGUI_Widget_T *g_num_v        = NULL;
static AkieGUI_Widget_T *g_perf_table   = NULL;
static AkieGUI_Widget_T *g_xy_canvas    = NULL;
static AkieGUI_Widget_T *g_plot_canvas  = NULL;

/* 简易二轴仿真状态（全部整数） */
static int     g_running = 0;
static int32_t g_ee_x    = 40;   /* 当前末端 X (-100..100) */
static int32_t g_ee_y    = 30;   /* 当前末端 Y (-100..100) */
static int32_t g_tgt_x   = 60;   /* 目标 X */
static int32_t g_tgt_y   = -25;  /* 目标 Y */
static int32_t g_speed   = 4;    /* 步进速度 */
static uint32_t g_tick_n = 0;

/* 双通道实时曲线采样缓冲 */
#define PLOT_SAMPLES 48
static int32_t g_series_ch1[PLOT_SAMPLES];
static int32_t g_series_ch2[PLOT_SAMPLES];

static void push_plot_sample(int32_t v1, int32_t v2) {
    memmove(&g_series_ch1[0], &g_series_ch1[1], sizeof(int32_t) * (PLOT_SAMPLES - 1));
    memmove(&g_series_ch2[0], &g_series_ch2[1], sizeof(int32_t) * (PLOT_SAMPLES - 1));
    g_series_ch1[PLOT_SAMPLES - 1] = v1;
    g_series_ch2[PLOT_SAMPLES - 1] = v2;
}

/* ---------- Canvas 绘制回调 ---------- */

static void draw_xy_view(AkieGUI_Widget_T *self, void *fb,
                         uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    (void)self;
    int32_t cx = (int32_t)x + (int32_t)(w / 2u);
    int32_t cy = (int32_t)y + (int32_t)(h / 2u);
    uint16_t r = (uint16_t)(((w < h ? w : h) / 2u) - 6u);

    /* 十字坐标轴与工作圆 */
    akiegui_draw_line(fb, (int32_t)x + 4, cy, (int32_t)(x + w) - 5, cy, AKI_RGB(0xFF263238), 0u);
    akiegui_draw_line(fb, cx, (int32_t)y + 4, cx, (int32_t)(y + h) - 5, AKI_RGB(0xFF263238), 0u);
    akiegui_draw_circle(fb, cx, cy, r, AKI_RGB(0xFF37474F), 0u);

    /* 映射逻辑坐标 [-100, 100] -> 画布像素 */
    int32_t ee_px  = cx + (g_ee_x  * (int32_t)r) / 100;
    int32_t ee_py  = cy - (g_ee_y  * (int32_t)r) / 100;
    int32_t tgt_px = cx + (g_tgt_x * (int32_t)r) / 100;
    int32_t tgt_py = cy - (g_tgt_y * (int32_t)r) / 100;

    /* 简易肘部中点（模拟两段 SCARA 机械臂） */
    int32_t elbow_px = (cx + ee_px) / 2 - (ee_py - cy) / 4;
    int32_t elbow_py = (cy + ee_py) / 2 + (ee_px - cx) / 4;

    /* 目标蓝虚线与目标点 */
    akiegui_draw_line(fb, ee_px, ee_py, tgt_px, tgt_py, AKI_RGB(0xFF29B6F6), 1u);
    akiegui_draw_circle(fb, tgt_px, tgt_py, 3u, AKI_RGB(0xFF29B6F6), 0u);

    /* 机械臂两连杆 + 关节圆点 + 末端 EE 圆点 */
    akiegui_draw_line(fb, cx, cy, elbow_px, elbow_py, AKI_RGB(0xFFCFD8DC), 0u);
    akiegui_draw_line(fb, elbow_px, elbow_py, ee_px, ee_py, AKI_RGB(0xFFECEFF1), 0u);
    akiegui_draw_circle(fb, cx, cy, 3u, AKI_RGB(0xFF90A4AE), 1u);
    akiegui_draw_circle(fb, elbow_px, elbow_py, 2u, AKI_RGB(0xFFFFB300), 1u);
    akiegui_draw_circle(fb, ee_px, ee_py, 3u, AKI_RGB(0xFF00E676), 1u);
}

static void draw_plot_view(AkieGUI_Widget_T *self, void *fb,
                           uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    (void)self;
    int32_t mid_y = (int32_t)y + (int32_t)(h / 2u);
    akiegui_draw_line(fb, (int32_t)x, mid_y, (int32_t)(x + w) - 1, mid_y, AKI_RGB(0xFF263238), 1u);

    AkieGUI_Canvas_DrawSeries(fb, x, y, w, h, g_series_ch1, PLOT_SAMPLES, -100, 100,
                              ARGB(0xFF29B6F6), 0u);
    AkieGUI_Canvas_DrawSeries(fb, x, y, w, h, g_series_ch2, PLOT_SAMPLES, -100, 100,
                              ARGB(0xFF00E676), 1u);
}

/* ---------- 交互回调 ---------- */

static void on_xy_touch(AkieGUI_Widget_T *self, uint16_t rx, uint16_t ry) {
    int32_t cx = (int32_t)(self->w / 2u);
    int32_t cy = (int32_t)(self->h / 2u);
    int32_t r  = (int32_t)(((self->w < self->h ? self->w : self->h) / 2u) - 6u);
    if (r <= 0) return;

    g_tgt_x = ((int32_t)rx - cx) * 100 / r;
    g_tgt_y = (cy - (int32_t)ry) * 100 / r;
    if (g_tgt_x < -95) g_tgt_x = -95;
    if (g_tgt_x >  95) g_tgt_x =  95;
    if (g_tgt_y < -95) g_tgt_y = -95;
    if (g_tgt_y >  95) g_tgt_y =  95;

    AkieGUI_NumberInput_SetValue(g_num_x, g_tgt_x);
    AkieGUI_Widget_MarkDirty(g_xy_canvas);
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void on_num_x_change(AkieGUI_Widget_T *self, int32_t val) {
    (void)self;
    g_tgt_x = val;
    AkieGUI_Widget_MarkDirty(g_xy_canvas);
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void on_num_v_change(AkieGUI_Widget_T *self, int32_t val) {
    (void)self;
    g_speed = val;
}

static void on_run(AkieGUI_Widget_T *widget) {
    (void)widget;
    g_running = 1;
    AkieGUI_Badge_SetState(g_ws_dot, ARGB(0xFF00E676), NULL);
    AkieGUI_Badge_SetState(g_motion_badge, ARGB(0xFF00E676), "Motion RUN");
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void on_stop(AkieGUI_Widget_T *widget) {
    (void)widget;
    g_running = 0;
    AkieGUI_Badge_SetState(g_ws_dot, ARGB(0xFFFF5252), NULL);
    AkieGUI_Badge_SetState(g_motion_badge, ARGB(0xFFFF5252), "Motion STOP");
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void demo_tick(void) {
    if (!g_running) return;
    g_tick_n++;

    /* 末端平滑逼近目标点 */
    if (g_ee_x < g_tgt_x) {
        g_ee_x = (g_ee_x + g_speed > g_tgt_x) ? g_tgt_x : (g_ee_x + g_speed);
    } else if (g_ee_x > g_tgt_x) {
        g_ee_x = (g_ee_x - g_speed < g_tgt_x) ? g_tgt_x : (g_ee_x - g_speed);
    }

    if (g_ee_y < g_tgt_y) {
        g_ee_y = (g_ee_y + g_speed > g_tgt_y) ? g_tgt_y : (g_ee_y + g_speed);
    } else if (g_ee_y > g_tgt_y) {
        g_ee_y = (g_ee_y - g_speed < g_tgt_y) ? g_tgt_y : (g_ee_y - g_speed);
    }

    push_plot_sample(g_ee_x, g_ee_y);

    /* 每 10 tick 局部更新表格单元格 */
    if ((g_tick_n % 10u) == 0u && g_perf_table) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", (int)g_ee_x);
        AkieGUI_Table_SetCell(g_perf_table, 1, 1, buf);
        snprintf(buf, sizeof(buf), "%d", (int)g_ee_y);
        AkieGUI_Table_SetCell(g_perf_table, 1, 2, buf);
    }

    AkieGUI_Widget_MarkDirty(g_xy_canvas);
    AkieGUI_Widget_MarkDirty(g_plot_canvas);
    AkieGUI_Widget_RedrawDirtyRegion();
}

static void build_widgets(void) {
    /* ---- 1. 顶部状态栏 Panel + 2 个 Badge ---- */
    AkieGUI_Widget_Add(AkieGUI_Panel_Create(
        0, 0, 320, 26, ARGB(0xFF111C2E), ARGB(0xFF00B0FF), 1u));

    g_ws_dot = AkieGUI_Badge_Create(
        6, 7, 12, 12, NULL, ARGB(0xFFFFB300), ARGB(0xFFFFFFFF), AKIEGUI_TRANSP, NULL);
    AkieGUI_Widget_Add(g_ws_dot);

    AkieGUI_Widget_Add(AkieGUI_Label_Create(
        22, 5, "SCARA 2-Axis", ARGB(0xFFFFFFFF), AKIEGUI_TRANSP, &ASCII_8x16));

    g_motion_badge = AkieGUI_Badge_Create(
        202, 3, 114, 20, "Motion IDLE",
        ARGB(0xFF78909C), ARGB(0xFFECEFF1), ARGB(0xFF1C2B3A), &ASCII_8x16);
    AkieGUI_Widget_Add(g_motion_badge);

    /* ---- 2. 左侧控制卡片 Panel ---- */
    AkieGUI_Widget_T *ctrl = AkieGUI_Panel_Create(
        4, 30, 148, 206, ARGB(0xFF16202C), ARGB(0xFF2B3D52), 1u);
    AkieGUI_Panel_SetTitle(ctrl, "Control", ARGB(0xFF81D4FA), &ASCII_8x16);
    AkieGUI_Widget_Add(ctrl);

    AkieGUI_Widget_T *btn_run = AkieGUI_Button_Create(
        10, 58, 64, 24, "Run", ARGB(0xFFFFFFFF), ARGB(0xFF2962FF), ARGB(0xFF0039CB));
    btn_run->on_click = on_run;
    AkieGUI_Widget_Add(btn_run);

    AkieGUI_Widget_T *btn_stop = AkieGUI_Button_Create(
        82, 58, 64, 24, "Stop", ARGB(0xFFFFFFFF), ARGB(0xFFD84315), ARGB(0xFFBF360C));
    btn_stop->on_click = on_stop;
    AkieGUI_Widget_Add(btn_stop);

    /* 目标 X 步进框 */
    AkieGUI_Widget_Add(AkieGUI_Label_Create(
        10, 88, "Target X", ARGB(0xFF90A4AE), AKIEGUI_TRANSP, &ASCII_8x16));
    g_num_x = AkieGUI_NumberInput_Create(
        10, 106, 136, 22, g_tgt_x, -95, 95, 10, 0,
        ARGB(0xFFFFFFFF), ARGB(0xFF0F1720), ARGB(0xFF1E3A5F), &ASCII_8x16);
    AkieGUI_NumberInput_SetUnit(g_num_x, "mm");
    AkieGUI_NumberInput_SetOnChange(g_num_x, on_num_x_change);
    AkieGUI_Widget_Add(g_num_x);

    /* 速度 V 步进框 */
    AkieGUI_Widget_Add(AkieGUI_Label_Create(
        10, 132, "Speed", ARGB(0xFF90A4AE), AKIEGUI_TRANSP, &ASCII_8x16));
    g_num_v = AkieGUI_NumberInput_Create(
        10, 150, 136, 22, g_speed, 1, 15, 1, 0,
        ARGB(0xFFFFFFFF), ARGB(0xFF0F1720), ARGB(0xFF1E3A5F), &ASCII_8x16);
    AkieGUI_NumberInput_SetUnit(g_num_v, "px");
    AkieGUI_NumberInput_SetOnChange(g_num_v, on_num_v_change);
    AkieGUI_Widget_Add(g_num_v);

    /* 底部状态 Table */
    g_perf_table = AkieGUI_Table_Create(
        10, 178, 136, 52, 3, 3,
        ARGB(0xFFECEFF1), ARGB(0xFF0F1720), ARGB(0xFF2B3D52), &ASCII_8x16);
    static const uint16_t col_w[3] = {52, 42, 42};
    AkieGUI_Table_SetColWidths(g_perf_table, col_w, 3);
    AkieGUI_Table_SetCell(g_perf_table, 0, 0, "Node");
    AkieGUI_Table_SetCell(g_perf_table, 0, 1, "X");
    AkieGUI_Table_SetCell(g_perf_table, 0, 2, "Y");
    AkieGUI_Table_SetCell(g_perf_table, 1, 0, "EE");
    AkieGUI_Table_SetCell(g_perf_table, 1, 1, "40");
    AkieGUI_Table_SetCell(g_perf_table, 1, 2, "30");
    AkieGUI_Table_SetCell(g_perf_table, 2, 0, "UI");
    AkieGUI_Table_SetCell(g_perf_table, 2, 1, "30Hz");
    AkieGUI_Table_SetCell(g_perf_table, 2, 2, "OK");
    AkieGUI_Widget_Add(g_perf_table);

    /* ---- 3. 右上 XY 视图 Canvas ---- */
    g_xy_canvas = AkieGUI_Canvas_Create(
        156, 30, 160, 122, ARGB(0xFF0F1720), ARGB(0xFF2B3D52), draw_xy_view);
    AkieGUI_Canvas_SetOnTouch(g_xy_canvas, on_xy_touch);
    AkieGUI_Widget_Add(g_xy_canvas);

    /* ---- 4. 右下实时曲线 Canvas ---- */
    g_plot_canvas = AkieGUI_Canvas_Create(
        156, 156, 160, 80, ARGB(0xFF0F1720), ARGB(0xFF2B3D52), draw_plot_view);
    AkieGUI_Widget_Add(g_plot_canvas);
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

    if (AkieGUI_MemInit(g_mem_pool, (uint32_t)sizeof(g_mem_pool)) != 0) return 1;
    if (AkieGUI_FBInit() != 0) return 2;
    if (AkieGUI_Win32_Init(hInstance, "AkieGUI - SCARA 2-Axis Demo", 2) != 0) {
        AkieGUI_Exit();
        return 3;
    }

    g_akiegui.send_frame = AkieGUI_Win32_SendFrame;
    g_akiegui.send_region = AkieGUI_Win32_SendRegion;

    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetDesktopColor(AKI_RGB(0xFF0B0F14));

    for (int i = 0; i < PLOT_SAMPLES; i++) {
        g_series_ch1[i] = g_ee_x;
        g_series_ch2[i] = g_ee_y;
    }

    build_widgets();
    AkieGUI_Widget_RedrawAll();

    AkieGUI_Win32_SetTick(demo_tick);
    if (lpCmdLine && strstr(lpCmdLine, "--smoke")) {
        AkieGUI_Win32_SetAutoClose(1000);
    }

    return AkieGUI_Win32_Run();
}
