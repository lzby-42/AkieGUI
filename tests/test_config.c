/* 配置覆盖测试（Issue 0004）：
 * 同一份源码分别以默认配置（16bpp）、24bpp 和 32bpp 覆盖配置编译三次。 */
#include "akiegui.h"
#include "akiegui_draw.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static _Alignas(32) uint8_t g_pool[512u * 1024u + 64u];
static int g_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

int main(void) {
    void *fb;
    akiegui_color_t color;

    setvbuf(stdout, NULL, _IONBF, 0);

#if defined(AKI_CONFIG_TEST_24BPP)
    CHECK(AKIEGUI_LCD_WIDTH == 64);
    CHECK(AKIEGUI_LCD_HEIGHT == 32);
    CHECK(AKIEGUI_LCD_BPP == 24);
    CHECK(sizeof(akiegui_color_t) == 4u);
#elif defined(AKI_CONFIG_TEST_OVERRIDE)
    CHECK(AKIEGUI_LCD_WIDTH == 128);
    CHECK(AKIEGUI_LCD_HEIGHT == 64);
    CHECK(AKIEGUI_LCD_BPP == 32);
    CHECK(sizeof(akiegui_color_t) == 4u);
#else
    CHECK(AKIEGUI_LCD_WIDTH == 320);
    CHECK(AKIEGUI_LCD_HEIGHT == 240);
    CHECK(AKIEGUI_LCD_BPP == 16);
    CHECK(sizeof(akiegui_color_t) == 2u);
#endif

    g_akiegui.send_frame = NULL; /* 只验证绘制，不提交 */
    CHECK(AkieGUI_MemInit(g_pool, sizeof(g_pool)) == 0);
    CHECK(AkieGUI_FBInit() == 0);
    fb = AkieGUI_GetDrawFB();
    CHECK(fb != NULL);
    CHECK(g_akiegui.fb_width == (uint32_t)AKIEGUI_LCD_WIDTH);
    CHECK(g_akiegui.fb_height == (uint32_t)AKIEGUI_LCD_HEIGHT);
    CHECK(g_akiegui.fb_bpp == (uint32_t)AKIEGUI_LCD_BPP);

    memset(fb, 0, g_akiegui.fb_size);
    color = akiegui_argb888_to_native(0xFF123456u);
    akiegui_draw_rect(fb, 0u, 0u, 1u, 1u, color);
#if AKIEGUI_LCD_BPP == 16
    CHECK(((uint16_t *)fb)[0] == color);
#elif AKIEGUI_LCD_BPP == 24
    {
        /* 24bpp 按 3 字节小端 BGR 写入，且不得覆盖下一个像素 */
        uint8_t *fb8 = (uint8_t *)fb;
        CHECK(fb8[0] == 0x56u);
        CHECK(fb8[1] == 0x34u);
        CHECK(fb8[2] == 0x12u);
        CHECK(fb8[3] == 0x00u);
        /* 填充整屏验证末像素不越界 */
        akiegui_draw_rect(fb, 0u, 0u, AKIEGUI_LCD_WIDTH, AKIEGUI_LCD_HEIGHT, color);
        {
            uint32_t last = ((uint32_t)AKIEGUI_LCD_WIDTH * AKIEGUI_LCD_HEIGHT - 1u) * 3u;
            CHECK(fb8[last + 0u] == 0x56u);
            CHECK(fb8[last + 1u] == 0x34u);
            CHECK(fb8[last + 2u] == 0x12u);
        }
    }
#else
    CHECK(((uint32_t *)fb)[0] == 0xFF123456u);
#endif

    CHECK(AkieGUI_FBDeInit() == 0);
    CHECK(AkieGUI_MemGetUsed() == 0u);

    if (g_failures == 0) {
        printf("test_config%s: OK (%dx%d/%dbpp)\n",
#if defined(AKI_CONFIG_TEST_24BPP)
               "_24",
#elif defined(AKI_CONFIG_TEST_OVERRIDE)
               "_override",
#else
               "",
#endif
               AKIEGUI_LCD_WIDTH, AKIEGUI_LCD_HEIGHT, AKIEGUI_LCD_BPP);
    }
    return g_failures == 0 ? 0 : 1;
}
