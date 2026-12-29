/* 绘制裁剪回归测试（Issue 0002）：
 * 所有绘制入口都不能写越帧缓冲；控件/图片/背景恢复同样要裁剪。 */
#include "akiegui.h"
#include "akiegui_draw.h"
#include "akiegui_font_chinese.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 320
#define H 240
#define GUARD 32768

static _Alignas(32) uint16_t g_fb[W * H + GUARD];
static _Alignas(32) uint8_t g_pool[512u * 1024u + 64u];
static int g_failures;
static uint16_t g_region_w;
static uint16_t g_region_h;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void reset_fb(uint16_t pattern) {
    int i;
    for (i = 0; i < W * H; ++i) g_fb[i] = pattern;
    for (i = W * H; i < W * H + GUARD; ++i) g_fb[i] = 0xAAAAu;
}

static int region_changed(int x0, int y0, int x1, int y1, uint16_t pattern) {
    int x, y, n = 0;
    for (y = y0; y < y1; ++y) {
        for (x = x0; x < x1; ++x) {
            if (g_fb[y * W + x] != pattern) n++;
        }
    }
    return n;
}

static int guard_dirty(void) {
    int i, n = 0;
    for (i = W * H; i < W * H + GUARD; ++i) {
        if (g_fb[i] != 0xAAAAu) n++;
    }
    return n;
}

static void on_frame(uint8_t *data, uint32_t len) {
    (void)data;
    (void)len;
}

static void on_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
    (void)x;
    (void)y;
    (void)data;
    g_region_w = w;
    g_region_h = h;
}

int main(void) {
    static uint8_t img4[4u * 4u * 4u];
    static uint8_t img2[2u * 2u * 4u];
    AkieGUI_Image_Info_T info4;
    AkieGUI_Image_Info_T info2;
    AkieGUI_Widget_T *img;

    setvbuf(stdout, NULL, _IONBF, 0);

    memset(g_fb, 0, sizeof(g_fb));
    g_akiegui.fb_width = W;
    g_akiegui.fb_height = H;
    g_akiegui.fb_bpp = 16u;
    g_akiegui.fb_size = (uint32_t)W * H * 2u;
    g_akiegui.draw_fb = g_fb;
    g_akiegui.disp_fb = g_fb;
    g_akiegui.send_frame = on_frame;
    g_akiegui.send_region = on_region;

    /* ---- 矩形裁剪 ---- */
    reset_fb(0x1111u);
    akiegui_draw_rect(g_fb, 310u, 238u, 40u, 20u, 0xF800u);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[238 * W + 319] == 0xF800u);
    CHECK(g_fb[239 * W + 0] == 0x1111u); /* 不得发生行回绕 */

    reset_fb(0x1111u);
    akiegui_draw_rect(g_fb, 0u, 0u, W, H, 0x07E0u);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[0] == 0x07E0u);
    CHECK(g_fb[H * W - 1] == 0x07E0u);

    reset_fb(0x1111u);
    akiegui_draw_rect(g_fb, 400u, 400u, 10u, 10u, 0xF800u);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[0] == 0x1111u);

    reset_fb(0x1111u);
    akiegui_draw_rect(g_fb, 100u, 100u, 0u, 10u, 0xF800u);
    CHECK(guard_dirty() == 0);

    /* ---- 字符/字符串裁剪 ---- */
    reset_fb(0x1111u);
    akiegui_draw_char(g_fb, 319u, 239u, 'W', 0xFFFFu, 0u, 1u, &ASCII_8x16);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[239 * W + 0] == 0x1111u);

    reset_fb(0x1111u);
    akiegui_draw_string(g_fb, 300u, 232u, "WWWW", 0xFFFFu, 0u, 1u, &ASCII_8x16);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[239 * W + 0] == 0x1111u); /* 无行回绕 */
    CHECK(region_changed(300, 232, W, H, 0x1111u) > 0);

    reset_fb(0x1111u);
    akiegui_draw_string(g_fb, 0u, 230u, "A", 0xFFFFu, 0u, 1u, &ASCII_8x16);
    CHECK(guard_dirty() == 0);

    /* ---- 图片控件裁剪（不缩放） ---- */
    reset_fb(0x1111u);
    memset(img4, 0xFF, sizeof(img4));
    info4.width = 4u;
    info4.height = 4u;
    info4.data = img4;
    info4.data_size = (uint32_t)sizeof(img4);
    img = AkieGUI_Image_Create(318u, 238u, 4u, 4u, &info4);
    CHECK(img != NULL);
    img->draw(img, g_fb);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[238 * W + 318] != 0x1111u);

    /* ---- 图片控件裁剪（缩放） ---- */
    reset_fb(0x1111u);
    memset(img2, 0xFF, sizeof(img2));
    info2.width = 2u;
    info2.height = 2u;
    info2.data = img2;
    info2.data_size = (uint32_t)sizeof(img2);
    img = AkieGUI_Image_Create(315u, 235u, 8u, 8u, &info2);
    CHECK(img != NULL);
    img->draw(img, g_fb);
    CHECK(guard_dirty() == 0);
    CHECK(g_fb[235 * W + 315] != 0x1111u);

    /* ---- CommitRegion 裁剪 ---- */
    CHECK(AkieGUI_CommitRegion(300u, 230u, 100u, 100u) == 0);
    CHECK(g_region_w == 20u);
    CHECK(g_region_h == 10u);
    CHECK(AkieGUI_CommitRegion(400u, 400u, 10u, 10u) == -1);

    /* ---- 背景恢复裁剪 ---- */
    CHECK(AkieGUI_MemInit(g_pool, sizeof(g_pool)) == 0);
    g_region_w = 0u;
    g_region_h = 0u;
    AkieGUI_BackupBackground();
    CHECK(g_region_w == 0u && g_region_h == 0u);
    AkieGUI_RestoreBackgroundArea(300u, 230u, 100u, 100u);
    CHECK(g_region_w == 20u);
    CHECK(g_region_h == 10u);
    AkieGUI_Widget_DeInit();

    /* ---- 中文字库 GBK 查表与绘制回归 ---- */
    memset(g_fb, 0, sizeof(g_fb));
    akiegui_draw_chinese_char(g_fb, 10, 10, "\xB9\xFE", 0xFFFFu, 0x0000u, 0u, &Chinese_20x20);
    {
        int ch_pixels = 0;
        for (int row = 10; row < 30; row++) {
            for (int col = 10; col < 30; col++) {
                if (g_fb[row * W + col] == 0xFFFFu) ch_pixels++;
            }
        }
        CHECK(ch_pixels > 0);
    }

    /* ---- 自定义裁剪区（set_clip / get_clip / reset_clip）四边隔离测试 ---- */
    {
        uint16_t cx0, cy0, cx1, cy1;
        /* 空裁剪区与屏外裁剪区返回 0 */
        akiegui_draw_set_clip(10, 10, 0, 20);
        CHECK(akiegui_draw_get_clip(&cx0, &cy0, &cx1, &cy1) == 0);
        akiegui_draw_set_clip(W + 10, 0, 20, 20);
        CHECK(akiegui_draw_get_clip(NULL, NULL, NULL, NULL) == 0);

        /* 有效裁剪区 [50, 70) x [50, 70)，绘制大矩形后区外像素必须严格不变 */
        memset(g_fb, 0, sizeof(g_fb));
        akiegui_draw_set_clip(50, 50, 20, 20);
        CHECK(akiegui_draw_get_clip(&cx0, &cy0, &cx1, &cy1) == 1);
        CHECK(cx0 == 50u && cy0 == 50u && cx1 == 70u && cy1 == 70u);

        akiegui_draw_rect(g_fb, 40, 40, 40, 40, 0xF800u);
        CHECK(g_fb[50 * W + 50] == 0xF800u);
        CHECK(g_fb[69 * W + 69] == 0xF800u);
        CHECK(g_fb[49 * W + 50] == 0x0000u);
        CHECK(g_fb[50 * W + 49] == 0x0000u);
        CHECK(g_fb[70 * W + 69] == 0x0000u);
        CHECK(g_fb[69 * W + 70] == 0x0000u);

        /* 左/上裁剪图片（验证 src_x0 / src_y0 源像素偏移） */
        static uint8_t quad_img[4 * 4 * 4];
        for (int y = 0; y < 4; y++) {
            for (int x = 0; x < 4; x++) {
                uint8_t *p = &quad_img[(y * 4 + x) * 4];
                p[0] = 0xFF;
                p[1] = (x >= 2 && y >= 2) ? 0x00 : 0xFF; /* 右下象限为绿，其余红 */
                p[2] = (x >= 2 && y >= 2) ? 0xFF : 0x00;
                p[3] = 0x00;
            }
        }
        AkieGUI_Image_Info_T qinfo = { 4, 4, quad_img, (uint32_t)sizeof(quad_img) };
        AkieGUI_Widget_T *qimg = AkieGUI_Image_Create(48, 48, 4, 4, &qinfo);
        CHECK(qimg != NULL);
        memset(g_fb, 0, sizeof(g_fb));
        akiegui_draw_set_clip(50, 50, 10, 10); /* 裁掉左 2 列与上 2 行，仅保留右下象限 */
        qimg->draw(qimg, g_fb);
        CHECK(g_fb[49 * W + 49] == 0x0000u); /* 裁剪区外未写入 */
        CHECK(g_fb[50 * W + 50] == akiegui_argb888_to_native(0xFF00FF00u)); /* 右下象限绿色 */
        CHECK(g_fb[51 * W + 51] == akiegui_argb888_to_native(0xFF00FF00u));

        /* 字符串左/上裁剪与完全屏外提前剪枝 */
        memset(g_fb, 0, sizeof(g_fb));
        akiegui_draw_set_clip(14, 14, 10, 10);
        akiegui_draw_string(g_fb, 10, 10, "AB", 0xFFFFu, 0x0000u, 0u, &ASCII_8x16);
        CHECK(g_fb[13 * W + 14] == 0x0000u); /* 上裁剪外为 0 */
        CHECK(g_fb[14 * W + 13] == 0x0000u); /* 左裁剪外为 0 */
        CHECK(g_fb[24 * W + 14] == 0x0000u); /* 下裁剪外为 0 */

        akiegui_draw_reset_clip();
    }

    if (g_failures == 0) {
        printf("test_draw: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
