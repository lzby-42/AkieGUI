/* Canvas（2D 自定义画布自动裁剪隔离、点击相对坐标、整数曲线）回归测试 */
#include "akiegui.h"
#include "akiegui_draw.h"
#include "akiegui_touch.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 320u
#define H 240u

static _Alignas(32) uint16_t g_fb[W * H];
static int g_failures = 0;
static int g_touch_calls = 0;
static uint16_t g_touch_rx = 0;
static uint16_t g_touch_ry = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void dummy_send_frame(uint8_t *data, uint32_t len) {
    (void)data; (void)len;
}

static void dummy_send_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
    (void)x; (void)y; (void)w; (void)h; (void)data;
}

static void on_canvas_draw(AkieGUI_Widget_T *self, void *fb,
                           uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    (void)self;
    /* 故意画一条超出画布边界的直线，验证自动裁剪保护 */
    akiegui_draw_line(fb, (int32_t)x - 20, (int32_t)y + 10,
                      (int32_t)x + (int32_t)w + 20, (int32_t)y + 10,
                      akiegui_argb888_to_native(0xFFFF0000u), 0u);

    /* 画一条 4 点曲线 */
    static const int32_t data[4] = {0, 50, 100, 25};
    AkieGUI_Canvas_DrawSeries(fb, x, y, w, h, data, 4u, 0, 100, 0xFF00FF00u, 0u);
}

static void on_canvas_touch(AkieGUI_Widget_T *self, uint16_t rx, uint16_t ry) {
    (void)self;
    g_touch_calls++;
    g_touch_rx = rx;
    g_touch_ry = ry;
}

int main(void) {
    const akiegui_color_t BG  = akiegui_argb888_to_native(0xFF0B0F14u);
    const akiegui_color_t RED = akiegui_argb888_to_native(0xFFFF0000u);
    const akiegui_color_t GRN = akiegui_argb888_to_native(0xFF00FF00u);

    memset(&g_akiegui, 0, sizeof(g_akiegui));
    g_akiegui.draw_fb = g_fb;
    g_akiegui.disp_fb = g_fb;
    g_akiegui.fb_width = W;
    g_akiegui.fb_height = H;
    g_akiegui.fb_bpp = 16u;
    g_akiegui.fb_size = (uint32_t)sizeof(g_fb);
    g_akiegui.send_frame = dummy_send_frame;
    g_akiegui.send_region = dummy_send_region;

    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetDesktopColor(BG);

    AkieGUI_Widget_T *cv = AkieGUI_Canvas_Create(
        40, 30, 100, 80, 0xFF101820u, 0xFF00B0FFu, on_canvas_draw);
    CHECK(cv != NULL);
    AkieGUI_Canvas_SetOnTouch(cv, on_canvas_touch);
    AkieGUI_Widget_Add(cv);
    AkieGUI_Widget_RedrawAll();
    CHECK(akiegui_draw_is_clip_enabled() == 0);

    /* 直线在画布内部 (x=41..138, y=41) 为红色，但在画布边框外 (x=39, x=140) 必须保持 BG */
    CHECK(g_fb[41 * W + 50] == RED);
    CHECK(g_fb[41 * W + 39] == BG);
    CHECK(g_fb[41 * W + 140] == BG);

    /* 曲线起点 (samples[0]=0 -> 内部底部 y=31+77=108, x=41) 应为绿色 */
    CHECK(g_fb[108 * W + 41] == GRN);

    /* 点击画布内部 (65, 55) -> 相对坐标 (25, 25) */
    akiegui_touch_feed(65, 55, 1);
    AkieGUI_ProcessTouch();
    akiegui_touch_feed(65, 55, 0);
    AkieGUI_ProcessTouch();
    CHECK(g_touch_calls == 1 && g_touch_rx == 25u && g_touch_ry == 25u);

    AkieGUI_Canvas_DeInit();
    AkieGUI_Widget_DeInit();

    if (g_failures == 0) {
        printf("test_canvas: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
