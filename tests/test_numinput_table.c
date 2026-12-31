/* NumberInput（定点步进框）与 Table（轻量数据表格）回归测试 */
#include "akiegui.h"
#include "akiegui_draw.h"
#include "akiegui_touch.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 320u
#define H 240u
#define GUARD 2048u

static _Alignas(32) uint16_t g_fb[W * H + GUARD];
static int g_failures = 0;
static int g_commit_regions = 0;
static uint16_t g_last_region_w = 0;
static uint16_t g_last_region_h = 0;
static int g_change_calls = 0;
static int32_t g_last_value = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void fill_guard(void) {
    for (uint32_t i = 0; i < GUARD; i++) g_fb[W * H + i] = 0xA55Au;
}

static int guard_dirty(void) {
    for (uint32_t i = 0; i < GUARD; i++) {
        if (g_fb[W * H + i] != 0xA55Au) return 1;
    }
    return 0;
}

static void dummy_send_frame(uint8_t *data, uint32_t len) {
    (void)data; (void)len;
}

static void dummy_send_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
    (void)x; (void)y; (void)data;
    g_commit_regions++;
    g_last_region_w = w;
    g_last_region_h = h;
}

static void on_num_change(AkieGUI_Widget_T *self, int32_t val) {
    (void)self;
    g_change_calls++;
    g_last_value = val;
}

int main(void) {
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

    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetDesktopColor(akiegui_argb888_to_native(0xFF0B0F14u));

    /* ---- 1. NumberInput 定点步进、钳位、无变化早退与触摸点击 ---- */
    AkieGUI_Widget_T *ni = AkieGUI_NumberInput_Create(
        20, 20, 140, 24,
        50, 0, 100, 5, 1, /* 5.0, [0.0, 10.0], step 0.5 */
        0xFFFFFFFFu, 0xFF102027u, 0xFF1E3A5Fu, &ASCII_8x16);
    CHECK(ni != NULL);
    AkieGUI_NumberInput_SetUnit(ni, "deg");
    AkieGUI_NumberInput_SetOnChange(ni, on_num_change);
    AkieGUI_Widget_Add(ni);
    AkieGUI_Widget_RedrawAll();

    CHECK(AkieGUI_NumberInput_GetValue(ni) == 50);

    /* 模拟点击左侧 [-]（x = 20 + 4 = 24） */
    akiegui_touch_feed(24, 30, 1);
    AkieGUI_ProcessTouch();
    akiegui_touch_feed(24, 30, 0);
    AkieGUI_ProcessTouch();
    CHECK(AkieGUI_NumberInput_GetValue(ni) == 45);
    CHECK(g_change_calls == 1 && g_last_value == 45);

    /* 模拟点击右侧 [+]（x = 20 + 140 - 4 = 156） */
    akiegui_touch_feed(156, 30, 1);
    AkieGUI_ProcessTouch();
    akiegui_touch_feed(156, 30, 0);
    AkieGUI_ProcessTouch();
    CHECK(AkieGUI_NumberInput_GetValue(ni) == 50);
    CHECK(g_change_calls == 2 && g_last_value == 50);

    /* 边界钳位 + 无变化早退 */
    AkieGUI_NumberInput_Step(ni, 100);
    CHECK(AkieGUI_NumberInput_GetValue(ni) == 100);
    CHECK(g_change_calls == 3);

    AkieGUI_NumberInput_SetValue(ni, 999); /* 仍为 100，应早退 */
    CHECK(g_change_calls == 3);

    AkieGUI_NumberInput_Step(ni, -1000);
    CHECK(AkieGUI_NumberInput_GetValue(ni) == 0);
    CHECK(g_change_calls == 4);

    /* ---- 2. Table 单元格局部标脏与无变化早退 ---- */
    AkieGUI_Widget_T *tbl = AkieGUI_Table_Create(
        10, 80, 300, 80, 4, 4,
        0xFFECEFF1u, 0xFF16202Cu, 0xFF2B3D52u, &ASCII_8x16);
    CHECK(tbl != NULL);

    static const uint16_t cols[4] = {76, 64, 80, 80};
    AkieGUI_Table_SetColWidths(tbl, cols, 4);
    AkieGUI_Table_SetHeaderStyle(tbl, 0xFF81D4FAu, 0xFF1C2B3Au);
    AkieGUI_Table_SetCell(tbl, 0, 0, "Node");
    AkieGUI_Table_SetCell(tbl, 0, 1, "Hz");
    AkieGUI_Table_SetCell(tbl, 0, 2, "Exec");
    AkieGUI_Table_SetCell(tbl, 0, 3, "Period");
    AkieGUI_Table_SetCell(tbl, 1, 0, "Motion");
    AkieGUI_Table_SetCell(tbl, 1, 1, "1000");

    AkieGUI_Widget_Add(tbl);
    AkieGUI_Widget_RedrawAll();

    /* 更新单个单元格：仅该单元格局部提交（w=64, h=20） */
    {
        int before = g_commit_regions;
        AkieGUI_Table_SetCell(tbl, 1, 1, "1002");
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(g_commit_regions == before + 1);
        CHECK(g_last_region_w == 64u && g_last_region_h == 20u);

        /* 同值再次 SetCell 应早退不提交 */
        AkieGUI_Table_SetCell(tbl, 1, 1, "1002");
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(g_commit_regions == before + 1);
    }

    CHECK(guard_dirty() == 0);

    AkieGUI_NumberInput_DeInit();
    AkieGUI_Table_DeInit();
    AkieGUI_Widget_DeInit();

    if (g_failures == 0) {
        printf("test_numinput_table: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
