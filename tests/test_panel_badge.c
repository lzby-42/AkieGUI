/* 2D 基础原语（pixel / line / circle）与 Panel / Badge 控件回归测试 */
#include "akiegui.h"
#include "akiegui_draw.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 320u
#define H 240u
#define GUARD 4096u

static _Alignas(32) uint16_t g_fb[W * H + GUARD];
static int g_failures = 0;
static int g_commit_regions = 0;

static void fill_guard(void) {
    for (uint32_t i = 0; i < GUARD; i++) {
        g_fb[W * H + i] = 0xA55Au;
    }
}

static int guard_dirty(void) {
    for (uint32_t i = 0; i < GUARD; i++) {
        if (g_fb[W * H + i] != 0xA55Au) return 1;
    }
    return 0;
}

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
    g_commit_regions++;
}

int main(void) {
    const akiegui_color_t BG   = akiegui_argb888_to_native(0xFF0B0F14u);
    const akiegui_color_t RED  = akiegui_argb888_to_native(0xFFFF0000u);
    const akiegui_color_t GRN  = akiegui_argb888_to_native(0xFF00FF00u);
    const akiegui_color_t BLU  = akiegui_argb888_to_native(0xFF0000FFu);
    const akiegui_color_t CARD = akiegui_argb888_to_native(0xFF16202Cu);

    memset(&g_akiegui, 0, sizeof(g_akiegui));
    g_akiegui.draw_fb = g_fb;
    g_akiegui.disp_fb = g_fb;
    g_akiegui.fb_width = W;
    g_akiegui.fb_height = H;
    g_akiegui.fb_bpp = 16u;
    g_akiegui.fb_size = W * H * 2u;
    g_akiegui.send_frame = dummy_send_frame;
    g_akiegui.send_region = dummy_send_region;
    fill_guard();

    /* ---- 1. pixel / line / circle 与裁剪区隔离 ---- */
    memset(g_fb, 0, W * H * 2u);
    akiegui_draw_set_clip(10, 10, 20, 20);
    akiegui_draw_pixel(g_fb, 9, 10, RED);    /* 裁剪区外 */
    akiegui_draw_pixel(g_fb, 10, 10, RED);   /* 裁剪区内 */
    CHECK(g_fb[10 * W + 9] == 0u);
    CHECK(g_fb[10 * W + 10] == RED);

    /* 实线与虚线 */
    akiegui_draw_line(g_fb, 5, 15, 35, 15, GRN, 0u);
    CHECK(g_fb[15 * W + 9] == 0u);
    CHECK(g_fb[15 * W + 10] == GRN);
    CHECK(g_fb[15 * W + 29] == GRN);
    CHECK(g_fb[15 * W + 30] == 0u);

    akiegui_draw_reset_clip();
    memset(g_fb, 0, W * H * 2u);
    akiegui_draw_line(g_fb, 0, 20, 15, 20, BLU, 1u);
    CHECK(g_fb[20 * W + 0] == BLU); /* step 0: 画 */
    CHECK(g_fb[20 * W + 4] == 0u);  /* step 4: 空 */
    CHECK(g_fb[20 * W + 8] == BLU); /* step 8: 画 */

    /* 实心圆与空心圆 */
    memset(g_fb, 0, W * H * 2u);
    akiegui_draw_circle(g_fb, 50, 50, 5, RED, 1u);
    CHECK(g_fb[50 * W + 50] == RED); /* 圆心被填充 */
    CHECK(g_fb[50 * W + 55] == RED); /* 右边界 */
    CHECK(g_fb[50 * W + 56] == 0u);  /* 圆外 */

    memset(g_fb, 0, W * H * 2u);
    akiegui_draw_circle(g_fb, 50, 50, 5, GRN, 0u);
    CHECK(g_fb[50 * W + 50] == 0u);  /* 空心圆心未填 */
    CHECK(g_fb[50 * W + 55] == GRN); /* 右边界 */

    /* ---- 2. Panel 默认处于 PANEL 图层（低于 DEFAULT 控件） ---- */
    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetDesktopColor(BG);

    AkieGUI_Widget_T *badge = AkieGUI_Badge_Create(
        30, 50, 96, 22, "Motion OK",
        0xFF00FF00u, 0xFFFFFFFFu, 0xFF1E2A38u, &ASCII_8x16);
    AkieGUI_Widget_T *dot = AkieGUI_Badge_Create(
        136, 54, 12, 12, NULL,
        0xFFFF0000u, 0xFFFFFFFFu, AKIEGUI_TRANSP, NULL);
    AkieGUI_Widget_T *panel = AkieGUI_Panel_Create(
        16, 16, 160, 80, 0xFF16202Cu, 0xFF00B0FFu, 1u);

    CHECK(panel != NULL && badge != NULL && dot != NULL);
    CHECK(AkieGUI_Widget_GetZOrder(panel) == AKIEGUI_LAYER_PANEL);
    CHECK(AkieGUI_Widget_GetZOrder(badge) == AKIEGUI_LAYER_DEFAULT);

    AkieGUI_Panel_SetTitle(panel, "Control", 0xFFFFFFFFu, &ASCII_8x16);

    /* 故意先添加 badge/dot，再添加 panel，DWM 仍应让 badge/dot 覆盖 panel */
    AkieGUI_Widget_Add(badge);
    AkieGUI_Widget_Add(dot);
    AkieGUI_Widget_Add(panel);
    AkieGUI_Widget_RedrawAll();

    /* 面板内部空白处为 CARD 底色，面板边框为蓝色 */
    CHECK(g_fb[80 * W + 20] == CARD);
    CHECK(g_fb[16 * W + 20] == akiegui_argb888_to_native(0xFF00B0FFu));
    /* 纯圆点徽标中心（136+6=142, 54+6=60）为红色 */
    CHECK(g_fb[60 * W + 142] == RED);

    /* 更新状态点颜色为绿色，局部刷新后立即生效 */
    AkieGUI_Badge_SetState(dot, 0xFF00FF00u, NULL);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[60 * W + 142] == GRN);

    /* 更新胶囊徽标文本与状态点颜色 */
    AkieGUI_Badge_SetState(badge, 0xFFFF0000u, "ERR");
    AkieGUI_Widget_RedrawDirtyRegion();
    /* 胶囊左侧圆点中心（x = 30+4+4 = 38, y = 50+11 = 61）应变为红色 */
    CHECK(g_fb[61 * W + 38] == RED);

    /* 负坐标与大半径越界绘制，哨兵必须 0 污染 */
    akiegui_draw_pixel(g_fb, -1, -1, RED);
    akiegui_draw_line(g_fb, -10, -10, 350, 260, GRN, 0u);
    akiegui_draw_circle(g_fb, -5, 0, 10, BLU, 1u);
    akiegui_draw_circle(g_fb, 1000, 1000, 500, RED, 0u);
    CHECK(guard_dirty() == 0);

    /* 极端 border_width > w/h 的 Panel 不得下溢或越界绘制 */
    {
        AkieGUI_Widget_T *tiny = AkieGUI_Panel_Create(
            0, 0, 4, 4, 0xFF16202Cu, 0xFFFF0000u, 10u);
        CHECK(tiny != NULL);
        memset(g_fb, 0, W * H * 2u);
        tiny->draw(tiny, g_fb);
        CHECK(g_fb[0] == RED);
        CHECK(g_fb[4] == 0u); /* 控件外不越界 */
        CHECK(guard_dirty() == 0);
    }

    /* Badge_SetState 同值调用应早退，不触发重绘 */
    {
        int before = g_commit_regions;
        AkieGUI_Badge_SetState(badge, 0xFFFF0000u, "ERR");
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(g_commit_regions == before);
    }

    /* 纯文字无圆点徽标（dot_color = AKIEGUI_TRANSP） */
    {
        AkieGUI_Widget_T *txt_only = AkieGUI_Badge_Create(
            180, 50, 64, 20, "IDLE", AKIEGUI_TRANSP, 0xFFFFFFFFu, 0xFF263238u, &ASCII_8x16);
        CHECK(txt_only != NULL);
        AkieGUI_Widget_Add(txt_only);
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(guard_dirty() == 0);
    }

    /* DeInit 后可重新创建 */
    AkieGUI_Panel_DeInit();
    AkieGUI_Badge_DeInit();
    AkieGUI_Widget_DeInit();

    if (g_failures == 0) {
        printf("test_panel_badge: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
