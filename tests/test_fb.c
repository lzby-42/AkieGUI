/* 单缓冲帧缓冲 + 内存池集成测试。
 * 回归点：Issue 0001 修复前，FBInit 的第一次分配之后内存池就不可再用。 */
#include "akiegui.h"

#include <stdio.h>
#include <string.h>

static uint8_t g_pool[512u * 1024u + 64u] __attribute__((aligned(32)));
static int g_frames;
static int g_regions;
static int g_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void on_frame(uint8_t *data, uint32_t len) {
    (void)data;
    (void)len;
    g_frames++;
}

static void on_region(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *data) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)data;
    g_regions++;
}

int main(void) {
    void *extra;
    uint32_t initial_free;
    uint32_t used_before_backup;

    setvbuf(stdout, NULL, _IONBF, 0);

    CHECK(AkieGUI_MemInit(g_pool, sizeof(g_pool)) == 0);
    initial_free = AkieGUI_MemGetFree();
    CHECK(initial_free > 0u);

    g_akiegui.send_frame = on_frame;
    g_akiegui.send_region = on_region;

    CHECK(AkieGUI_FBInit() == 0);
    CHECK(g_akiegui.fb1 != NULL);
    CHECK(g_akiegui.fb2 == NULL);
    CHECK(g_akiegui.draw_fb == g_akiegui.fb1);
    CHECK(g_akiegui.disp_fb == g_akiegui.fb1);
    CHECK(g_akiegui.fb_width == AkieGUI_LCD_WIDTH);
    CHECK(g_akiegui.fb_height == AkieGUI_LCD_HEIGHT);
    CHECK(g_akiegui.fb_bpp == AkieGUI_LCD_BPP);
    CHECK((((uintptr_t)g_akiegui.fb1) % 32u) == 0u);

    /* 关键回归：帧缓冲分配后，内存池必须还能继续工作 */
    extra = AkieGUI_MemAlloc(1024);
    CHECK(extra != NULL);
    CHECK((((uintptr_t)extra) % 32u) == 0u);
    AkieGUI_MemFree(extra);
    CHECK(AkieGUI_MemGetUsed() > 0u); /* 帧缓冲仍占用 */

    memset(AkieGUI_GetDrawFB(), 0, g_akiegui.fb_size);
    CHECK(AkieGUI_Commit() == 0);
    CHECK(g_frames == 1);

    /* 背景备份是第二次整帧分配，原缺陷下会触发 FatalError/HALT */
    used_before_backup = AkieGUI_MemGetUsed();
    AkieGUI_BackupBackground();
    CHECK(AkieGUI_MemGetUsed() > used_before_backup);
    CHECK(AkieGUI_MemGetFree() < initial_free);
    AkieGUI_Widget_DeInit();
    CHECK(AkieGUI_MemGetUsed() == used_before_backup);

    CHECK(AkieGUI_CommitRegion(10u, 10u, 100u, 100u) == 0);
    CHECK(g_regions == 1);

    CHECK(AkieGUI_FBDeInit() == 0);
    CHECK(g_akiegui.fb1 == NULL);
    CHECK(AkieGUI_MemGetUsed() == 0u);
    CHECK(AkieGUI_MemGetFree() == initial_free);

    if (g_failures == 0) {
        printf("test_fb: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
