/* DWM Z 序图层与脏矩形自底向上合成回归测试（含 P0/P1 分支覆盖） */
#include "akiegui.h"
#include "akiegui_draw.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define W 320u
#define H 240u

static _Alignas(32) uint16_t g_fb[W * H];
static _Alignas(32) uint8_t  g_pool[512u * 1024u + 64u];
static int g_failures = 0;
static int g_commit_frames = 0;
static int g_commit_regions = 0;
static int g_bg_cb_calls = 0;
static uint16_t g_bg_cb_clip_w = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void dummy_send_frame(uint8_t *data, uint32_t len) {
    (void)data;
    (void)len;
    g_commit_frames++;
}

static void dummy_send_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
    (void)x; (void)y; (void)w; (void)h; (void)data;
    g_commit_regions++;
}

static void custom_bg_drawer(void *fb, uint16_t x, uint16_t y, uint16_t w, uint16_t h) {
    uint16_t cx0, cy0, cx1, cy1;
    g_bg_cb_calls++;
    if (akiegui_draw_get_clip(&cx0, &cy0, &cx1, &cy1)) {
        g_bg_cb_clip_w = (uint16_t)(cx1 - cx0);
    }
    akiegui_draw_rect(fb, x, y, w, h, 0x3333u);
}

static void box_draw(AkieGUI_Widget_T *self, void *fb) {
    akiegui_draw_rect(fb, self->x, self->y, self->w, self->h, self->back_color);
}

static void dummy_click(AkieGUI_Widget_T *self) {
    (void)self;
}

static void init_box(AkieGUI_Widget_T *box, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                     int16_t z, akiegui_color_t color) {
    memset(box, 0, sizeof(*box));
    box->type = AKIEGUI_WIDGET_BUTTON;
    box->x = x;
    box->y = y;
    box->w = w;
    box->h = h;
    box->z_order = z;
    box->back_color = color;
    box->state = AKIEGUI_STATE_VISIBLE | AKIEGUI_STATE_ENABLED;
    box->draw = box_draw;
    box->on_click = dummy_click;
}

int main(void) {
    const akiegui_color_t BG_COLOR = 0x1111u;
    const akiegui_color_t COLOR_A  = 0xF800u; /* 红 */
    const akiegui_color_t COLOR_B  = 0x07E0u; /* 绿 */
    const akiegui_color_t COLOR_C  = 0x001Fu; /* 蓝 */

    memset(&g_akiegui, 0, sizeof(g_akiegui));
    g_akiegui.draw_fb = g_fb;
    g_akiegui.disp_fb = g_fb;
    g_akiegui.fb_width = W;
    g_akiegui.fb_height = H;
    g_akiegui.fb_bpp = 16u;
    g_akiegui.fb_size = (uint32_t)sizeof(g_fb);
    g_akiegui.send_frame = dummy_send_frame;
    g_akiegui.send_region = dummy_send_region;

    CHECK(AkieGUI_MemInit(g_pool, sizeof(g_pool)) == 0);
    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetDesktopColor(BG_COLOR);

    /* ---- 1. Z-order 绘制顺序、同层 FIFO、重复 Add 与 HitTest ---- */
    AkieGUI_Widget_T top_box, bot_box, fifo_a, fifo_b;
    init_box(&top_box, 20, 20, 40, 40, AKIEGUI_LAYER_OVERLAY, COLOR_A);
    init_box(&bot_box, 30, 30, 40, 40, AKIEGUI_LAYER_PANEL,   COLOR_B);

    AkieGUI_Widget_Add(&top_box);
    AkieGUI_Widget_Add(&bot_box);
    AkieGUI_Widget_RedrawAll();

    CHECK(g_fb[35 * W + 35] == COLOR_A);
    CHECK(g_fb[65 * W + 65] == COLOR_B);
    CHECK(AkieGUI_Widget_HitTest(35, 35) == &top_box);
    CHECK(AkieGUI_Widget_HitTest(65, 65) == &bot_box);
    CHECK(AkieGUI_Widget_HitTest(0, 0) == NULL);

    /* 禁用控件不应被 HitTest 命中，穿透到底层 */
    top_box.state &= (uint8_t)~AKIEGUI_STATE_ENABLED;
    CHECK(AkieGUI_Widget_HitTest(35, 35) == &bot_box);
    top_box.state |= AKIEGUI_STATE_ENABLED;

    /* 动态提升 bot_box 到 MODAL 层 */
    AkieGUI_Widget_SetZOrder(&bot_box, AKIEGUI_LAYER_MODAL);
    CHECK(AkieGUI_Widget_GetZOrder(&bot_box) == AKIEGUI_LAYER_MODAL);
    CHECK(AkieGUI_Widget_GetZOrder(NULL) == 0);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[35 * W + 35] == COLOR_B);
    CHECK(AkieGUI_Widget_HitTest(35, 35) == &bot_box);

    /* 同值 SetZOrder 应早退且不标脏 */
    {
        int prev_regions = g_commit_regions;
        AkieGUI_Widget_SetZOrder(&bot_box, AKIEGUI_LAYER_MODAL);
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(g_commit_regions == prev_regions);
    }

    /* 同 Z 序 FIFO：后添加的 fifo_b 覆盖 fifo_a；重复 Add(fifo_a) 后 fifo_a 置顶 */
    init_box(&fifo_a, 160, 20, 30, 30, AKIEGUI_LAYER_DEFAULT, COLOR_A);
    init_box(&fifo_b, 165, 25, 30, 30, AKIEGUI_LAYER_DEFAULT, COLOR_C);
    AkieGUI_Widget_Add(&fifo_a);
    AkieGUI_Widget_Add(&fifo_b);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[30 * W + 170] == COLOR_C);
    CHECK(AkieGUI_Widget_HitTest(170, 30) == &fifo_b);

    AkieGUI_Widget_Add(&fifo_a); /* 重复 Add：移至同层末尾 */
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[30 * W + 170] == COLOR_A);
    CHECK(AkieGUI_Widget_HitTest(170, 30) == &fifo_a);

    /* ---- 2. 隐藏控件防无限重绘 + Remove -> Add 复用 ---- */
    fifo_a.state &= (uint8_t)~AKIEGUI_STATE_VISIBLE;
    AkieGUI_Widget_MarkDirty(&fifo_a);
    {
        int before = g_commit_regions;
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(g_commit_regions == before + 1);
        CHECK(g_fb[30 * W + 170] == COLOR_C); /* 隐藏后露出 fifo_b */
        CHECK(AkieGUI_Widget_HitTest(170, 30) == &fifo_b);

        /* 第二次刷新必须为 0 提交（验证无死循环重绘） */
        AkieGUI_Widget_RedrawDirtyRegion();
        CHECK(g_commit_regions == before + 1);
    }
    fifo_a.state |= AKIEGUI_STATE_VISIBLE;

    /* Remove 不应清除 VISIBLE，再次 Add 应正常显示 */
    AkieGUI_Widget_Remove(&bot_box);
    CHECK((bot_box.state & AKIEGUI_STATE_VISIBLE) != 0u);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[35 * W + 35] == COLOR_A);

    AkieGUI_Widget_Add(&bot_box);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[35 * W + 35] == COLOR_B);

    /* ---- 3. 移动与移除擦除旧区域 ---- */
    AkieGUI_Widget_Move(&bot_box, 100, 100);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[35 * W + 35] == COLOR_A);
    CHECK(g_fb[65 * W + 65] == BG_COLOR);
    CHECK(g_fb[110 * W + 110] == COLOR_B);

    /* ---- 4. 背景恢复三选一优先级（BackgroundDrawer > BackupFB > DesktopColor） ---- */
    AkieGUI_Widget_RemoveAll();
    AkieGUI_Widget_RedrawDirtyRegion(); /* RemoveAll 应自动标脏并擦除旧画面 */
    CHECK(g_fb[110 * W + 110] == BG_COLOR);

    /* 写入特征底图并 BackupBackground */
    akiegui_draw_rect(g_fb, 0, 0, W, H, 0x2222u);
    AkieGUI_BackupBackground();

    AkieGUI_Widget_T bg_test;
    init_box(&bg_test, 10, 10, 20, 20, 0, COLOR_A);
    AkieGUI_Widget_Add(&bg_test);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[15 * W + 15] == COLOR_A);

    /* 移除后应恢复为 BackupFB (0x2222) 而非 DesktopColor (0x1111) */
    AkieGUI_Widget_Remove(&bg_test);
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_fb[15 * W + 15] == 0x2222u);

    /* 注册 BackgroundDrawer，应优先于 BackupFB (0x3333) */
    AkieGUI_Widget_SetBackgroundDrawer(custom_bg_drawer);
    AkieGUI_Widget_Add(&bg_test);
    AkieGUI_Widget_RedrawDirtyRegion();
    AkieGUI_Widget_Remove(&bg_test);
    g_bg_cb_calls = 0;
    AkieGUI_Widget_RedrawDirtyRegion();
    CHECK(g_bg_cb_calls == 1);
    CHECK(g_bg_cb_clip_w == 20u);
    CHECK(g_fb[15 * W + 15] == 0x3333u);

    /* 撤销回调与备份，恢复桌面底色 */
    AkieGUI_Widget_SetBackgroundDrawer(NULL);
    AkieGUI_Widget_DeInit();
    AkieGUI_Widget_Init();
    AkieGUI_Widget_SetDesktopColor(BG_COLOR);
    AkieGUI_Widget_RedrawAll();

    /* ---- 5. DrawDirtyAll、MarkRegionDirty、ClearDirtyRegion 与未入链 SetZOrder ---- */
    {
        AkieGUI_Widget_T orphan;
        int prev_frames = g_commit_frames;
        init_box(&orphan, 200, 100, 20, 20, 0, COLOR_A);
        AkieGUI_Widget_SetZOrder(&orphan, 50);
        CHECK(AkieGUI_Widget_GetZOrder(&orphan) == 50);
        CHECK(AkieGUI_Widget_GetCount() == 0u);

        /* MarkDirty 后被 ClearDirtyRegion 完全覆盖，不应“复活” */
        AkieGUI_Widget_Add(&orphan);
        AkieGUI_Widget_ClearDirtyRegion(190, 90, 40, 40);
        AkieGUI_Widget_DrawDirtyAll();
        CHECK(g_commit_frames == prev_frames);

        /* 手动 MarkRegionDirty 后 DrawDirtyAll 应提交整帧 */
        AkieGUI_Widget_MarkRegionDirty(200, 100, 20, 20);
        AkieGUI_Widget_DrawDirtyAll();
        CHECK(g_commit_frames == prev_frames + 1);
        /* 无脏区再次调用不提交 */
        AkieGUI_Widget_DrawDirtyAll();
        CHECK(g_commit_frames == prev_frames + 1);
    }

    /* ---- 6. 透明 Label 长短文本切换 0 残影 ---- */
    AkieGUI_Widget_T *lbl = AkieGUI_Label_Create(
        10, 180, "Running", 0xFFFFFFFFu, AKIEGUI_TRANSP, &ASCII_8x16);
    CHECK(lbl != NULL);
    AkieGUI_Widget_Add(lbl);
    AkieGUI_Widget_RedrawDirtyRegion();

    {
        int g_pixels = 0;
        for (int r = 180; r < 196; r++) {
            for (int c = 60; c < 68; c++) {
                if (g_fb[r * W + c] != BG_COLOR) g_pixels++;
            }
        }
        CHECK(g_pixels > 0);
    }

    AkieGUI_Label_SetText(lbl, "Paused");
    AkieGUI_Widget_RedrawDirtyRegion();
    {
        int leftover = 0;
        for (int r = 180; r < 196; r++) {
            for (int c = 60; c < 68; c++) {
                if (g_fb[r * W + c] != BG_COLOR) leftover++;
            }
        }
        CHECK(leftover == 0);
    }

    /* ---- 7. 突破 20 个控件上限 ---- */
    AkieGUI_Widget_T extra[25];
    AkieGUI_Widget_RemoveAll();
    for (int i = 0; i < 25; i++) {
        init_box(&extra[i], (uint16_t)(i * 2), 0, 2, 2, (int16_t)i, COLOR_A);
        AkieGUI_Widget_Add(&extra[i]);
    }
    CHECK(AkieGUI_Widget_GetCount() == 25u);

    AkieGUI_Widget_DeInit();

    if (g_failures == 0) {
        printf("test_zorder: OK (frames=%d regions=%d)\n", g_commit_frames, g_commit_regions);
    }
    return g_failures == 0 ? 0 : 1;
}
