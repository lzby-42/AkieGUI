/* 错误上下文测试：
 * 验证 OnError 能收到文件、行号、函数、表达式、用户消息。 */
#include "akiegui.h"

#include <stdio.h>
#include <string.h>

static int g_failures;
static int g_called;
static AkieGUI_ErrorInfo g_info;
static int g_expected_line;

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

static void trigger_check(void) {
    g_expected_line = __LINE__ + 1;
    AKIEGUI_CHECK(1 == 2, AKIEGUI_ERR_PARAM);
}

static int has_path_separator(const char *s) {
    return s != NULL && (strchr(s, '/') != NULL || strchr(s, '\\') != NULL);
}

int main(void) {
    const AkieGUI_ErrorInfo *last;

    setvbuf(stdout, NULL, _IONBF, 0);
    AkieGUI_SetErrorHandler(on_error, NULL);

    /* ---- AKIEGUI_CHECK：file / line / func / expr ---- */
    trigger_check();
    CHECK(g_called == 1);
    CHECK(g_info.code == AKIEGUI_ERR_PARAM);
    CHECK(g_info.ctx == AKIEGUI_ERR_CTX_TASK);
    CHECK(g_info.fatal == 0);
    CHECK(g_info.site.file != NULL);
    CHECK(g_info.site.file_name != NULL);
    CHECK(strstr(g_info.site.file, "test_error.c") != NULL);
    CHECK(strstr(g_info.site.file_name, "test_error.c") != NULL);
    CHECK(!has_path_separator(g_info.site.file_name));
    CHECK(g_info.site.func != NULL);
    CHECK(strcmp(g_info.site.func, "trigger_check") == 0);
    CHECK(g_info.site.expr != NULL);
    CHECK(strcmp(g_info.site.expr, "1 == 2") == 0);
    CHECK(g_info.site.line == g_expected_line);
    CHECK(g_info.msg == NULL);

    /* ---- 最近一次完整错误信息 ---- */
    last = AkieGUI_GetLastErrorInfo();
    CHECK(last == &g_info || last->code == g_info.code);
    CHECK(last->site.line == g_expected_line);
    CHECK(AkieGUI_GetLastError() == AKIEGUI_ERR_PARAM);

    /* ---- 带用户消息 ---- */
    g_called = 0;
    AKIEGUI_NOTIFY_ERROR_MSG(AKIEGUI_ERR_INIT, AKIEGUI_ERR_CTX_TASK, "初始化失败，请检查配置");
    CHECK(g_called == 1);
    CHECK(g_info.code == AKIEGUI_ERR_INIT);
    CHECK(g_info.msg != NULL);
    CHECK(strcmp(g_info.msg, "初始化失败，请检查配置") == 0);
    CHECK(g_info.site.file != NULL);
    CHECK(g_info.site.line > 0);

    /* ---- 旧 API 仍可用：无位置信息 ---- */
    g_called = 0;
    AkieGUI_NotifyError(AKIEGUI_ERR_PARAM, AKIEGUI_ERR_CTX_TASK);
    CHECK(g_called == 1);
    CHECK(g_info.code == AKIEGUI_ERR_PARAM);
    CHECK(g_info.site.file == NULL);
    CHECK(g_info.site.file_name == NULL);
    CHECK(g_info.site.func == NULL);
    CHECK(g_info.site.expr == NULL);
    CHECK(g_info.site.line == 0);
    CHECK(g_info.msg == NULL);

    /* ---- 显式位置 + 消息 ---- */
    g_called = 0;
    {
        AkieGUI_ErrorSite site = { "src/demo.c", "demo_func", "x > 0", 42, NULL };
        AkieGUI_NotifyErrorEx(AKIEGUI_ERR_APP, AKIEGUI_ERR_CTX_TASK, &site, "demo message");
    }
    CHECK(g_called == 1);
    CHECK(g_info.code == AKIEGUI_ERR_APP);
    CHECK(g_info.site.file != NULL && strcmp(g_info.site.file, "src/demo.c") == 0);
    CHECK(g_info.site.file_name != NULL && strcmp(g_info.site.file_name, "demo.c") == 0);
    CHECK(g_info.site.func != NULL && strcmp(g_info.site.func, "demo_func") == 0);
    CHECK(g_info.site.expr != NULL && strcmp(g_info.site.expr, "x > 0") == 0);
    CHECK(g_info.site.line == 42);
    CHECK(g_info.msg != NULL && strcmp(g_info.msg, "demo message") == 0);

    /* ---- 恢复默认钩子，不影响其他测试 ---- */
    AkieGUI_SetErrorHandler(NULL, NULL);

    if (g_failures == 0) {
        printf("test_error: OK\n");
    }
    return g_failures == 0 ? 0 : 1;
}
