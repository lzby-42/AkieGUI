/* 错误处理回归测试：
 * 分别在 AKIEGUI_ERROR_TRACE=0（默认精简）与 AKIEGUI_ERROR_TRACE=1（位置追踪）下验证。 */
#include "akiegui.h"

#include <stdio.h>
#include <string.h>

static int g_failures;
static int g_called;
static AkieGUI_ErrorInfo g_info;
#if AKIEGUI_ERROR_TRACE
static int g_expected_line;
#endif

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

static void on_error(const AkieGUI_ErrorInfo *info, void *user) {
    (void)user;
    g_info = *info;
    g_called++;
}

static void trigger_notify(void) {
#if AKIEGUI_ERROR_TRACE
    g_expected_line = __LINE__ + 2;
#endif
    AKIEGUI_NOTIFY_ERROR(AKIEGUI_ERR_PARAM, AKIEGUI_ERR_CTX_TASK);
}

int main(void) {
    const AkieGUI_ErrorInfo *last;

    setvbuf(stdout, NULL, _IONBF, 0);
    AkieGUI_SetErrorHandler(on_error, NULL);

    /* ---- 基本通知 ---- */
    trigger_notify();
    CHECK(g_called == 1);
    CHECK(g_info.code == AKIEGUI_ERR_PARAM);
    CHECK(g_info.ctx == AKIEGUI_ERR_CTX_TASK);
    CHECK(g_info.fatal == 0u);

#if AKIEGUI_ERROR_TRACE
    CHECK(g_info.site.file != NULL);
    CHECK(strstr(g_info.site.file, "test_error.c") != NULL);
    CHECK(g_info.site.func != NULL);
    CHECK(strcmp(g_info.site.func, "trigger_notify") == 0);
    CHECK(g_info.site.line == g_expected_line);
#endif

    /* ---- 最近一次错误 ---- */
    last = AkieGUI_GetLastErrorInfo();
    CHECK(last->code == AKIEGUI_ERR_PARAM);
    CHECK(AkieGUI_GetLastError() == AKIEGUI_ERR_PARAM);

    /* ---- AKIEGUI_ERR_NONE 不应触发回调 ---- */
    g_called = 0;
    AKIEGUI_NOTIFY_ERROR(AKIEGUI_ERR_NONE, AKIEGUI_ERR_CTX_TASK);
    CHECK(g_called == 0);

    /* ---- 清除回调后不应崩溃，且仍更新 last error ---- */
    AkieGUI_SetErrorHandler(NULL, NULL);
    AKIEGUI_NOTIFY_ERROR(AKIEGUI_ERR_INIT, AKIEGUI_ERR_CTX_TASK);
    CHECK(AkieGUI_GetLastError() == AKIEGUI_ERR_INIT);

    if (g_failures == 0) {
        printf("test_error%s: OK\n", AKIEGUI_ERROR_TRACE ? "_trace" : "");
    }
    return g_failures == 0 ? 0 : 1;
}
