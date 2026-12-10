/* 配置覆盖测试（Issue 0004）：
 * 同一份源码分别以默认配置和 -DAKIEGUI_LCD_* 覆盖配置编译两次。 */
#include "akiegui.h"
#include "akiegui_draw.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint8_t g_pool[512u * 1024u + 64u] __attribute__((aligned(32)));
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
    akiegui_color_t white;

    setvbuf(stdout, NULL, _IONBF, 0);

#if defined(AKI_CONFIG_TEST_OVERRIDE)
    CHECK(AkieGUI_LCD_WIDTH == 128);
    CHECK(AkieGUI_LCD_HEIGHT == 64);
    CHECK(AkieGUI_LCD_BPP == 32);
    CHECK(sizeof(akiegui_color_t) == 4u);
#else
    CHECK(AkieGUI_LCD_WIDTH == 320);
    CHECK(AkieGUI_LCD_HEIGHT == 240);
    CHECK(AkieGUI_LCD_BPP == 16);
    CHECK(sizeof(akiegui_color_t) == 2u);
#endif

    g_akiegui.send_frame = NULL; /* 只验证绘制，不提交 */
    CHECK(AkieGUI_MemInit(g_pool, sizeof(g_pool)) == 0);
    CHECK(AkieGUI_FBInit() == 0);
    fb = AkieGUI_GetDrawFB();
    CHECK(fb != NULL);
    CHECK(g_akiegui.fb_width == (uint32_t)AkieGUI_LCD_WIDTH);
    CHECK(g_akiegui.fb_height == (uint32_t)AkieGUI_LCD_HEIGHT);
    CHECK(g_akiegui.fb_bpp == (uint32_t)AkieGUI_LCD_BPP);

    white = akiegui_argb888_to_native(0xFFFFFFFFu);
    akiegui_draw_rect(fb, 0u, 0u, 1u, 1u, white);
#if AkieGUI_LCD_BPP == 16
    CHECK(((uint16_t *)fb)[0] == 0xFFFFu);
#else
    CHECK(((uint32_t *)fb)[0] == 0xFFFFFFFFu);
#endif

    CHECK(AkieGUI_FBDeInit() == 0);
    CHECK(AkieGUI_MemGetUsed() == 0u);

    if (g_failures == 0) {
        printf("test_config%s: OK (%dx%d/%dbpp)\n",
#if defined(AKI_CONFIG_TEST_OVERRIDE)
               "_override",
#else
               "",
#endif
               AkieGUI_LCD_WIDTH, AkieGUI_LCD_HEIGHT, AkieGUI_LCD_BPP);
    }
    return g_failures == 0 ? 0 : 1;
}
