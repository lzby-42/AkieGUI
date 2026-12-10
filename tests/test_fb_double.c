/* 双缓冲集成测试（该目标以 -DAKIEGUI_DOUBLE_BUFFER_MODE=1 编译）。
 * 回归点：Issue 0001 修复前，第二次分配失败，FBInit 会 FatalError/HALT。 */
#include "akiegui.h"

#include <stdint.h>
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
    uint32_t initial_free;

    setvbuf(stdout, NULL, _IONBF, 0);
    CHECK(AkieGUI_DOUBLE_BUFFER_MODE == AkieGUI_DOUBLE_BUFFER_EN);

    CHECK(AkieGUI_MemInit(g_pool, sizeof(g_pool)) == 0);
    initial_free = AkieGUI_MemGetFree();

    g_akiegui.send_frame = on_frame;
    g_akiegui.send_region = on_region;

    CHECK(AkieGUI_FBInit() == 0);
    CHECK(g_akiegui.fb1 != NULL);
    CHECK(g_akiegui.fb2 != NULL);
    CHECK(g_akiegui.fb1 != g_akiegui.fb2);
    CHECK(g_akiegui.draw_fb == g_akiegui.fb1);
    CHECK(g_akiegui.disp_fb == g_akiegui.fb2);
    CHECK((((uintptr_t)g_akiegui.fb1) % 32u) == 0u);
    CHECK((((uintptr_t)g_akiegui.fb2) % 32u) == 0u);

    /* 双缓冲之后仍能分配（原缺陷下在这里已经开始失败） */
    {
        void *extra = AkieGUI_MemAlloc(4096);
        CHECK(extra != NULL);
        AkieGUI_MemFree(extra);
    }

    memset(AkieGUI_GetDrawFB(), 0, g_akiegui.fb_size);
    CHECK(AkieGUI_Commit() == 0);
    CHECK(g_frames == 1);

    AkieGUI_SwapBuffer();
    CHECK(g_akiegui.draw_fb == g_akiegui.fb2);
    CHECK(g_akiegui.disp_fb == g_akiegui.fb1);

    CHECK(AkieGUI_CommitRegion(0u, 0u, 10u, 10u) == 0);
    CHECK(g_regions == 1);

    CHECK(AkieGUI_FBDeInit() == 0);
    CHECK(AkieGUI_MemGetUsed() == 0u);
    CHECK(AkieGUI_MemGetFree() == initial_free);

    if (g_failures == 0) {
        printf("test_fb_double: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
