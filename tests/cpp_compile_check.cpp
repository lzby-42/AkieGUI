// C++ 头文件兼容性检查（对应上游 PR #6 的 extern "C" 支持）
#include "akiegui.h"

static void on_error(const AkieGUI_ErrorInfo *info, void *user) {
    (void)info;
    (void)user;
}

int main() {
    AkieGUI_SetErrorHandler(on_error, nullptr);
    return 0;
}
