# AkieGUI Win32 窗口宿主

把 AkieGUI 的帧缓冲显示到 Win32 窗口，并把鼠标输入接回触摸接口。

## 构建

Windows（MinGW-w64 / MSYS2，GCC 或 Clang）：

```powershell
cmake -S platform/win32 -B build-win32 -G Ninja
cmake --build build-win32
build-win32/akiegui_win32_demo.exe
```

冒烟模式（窗口显示约 1 秒后自动关闭，用于 CI/命令行验证）：

```powershell
build-win32/akiegui_win32_demo.exe --smoke
```

## 操作

- 鼠标左键：按下/抬起按钮；
- 鼠标拖动：保持按下状态移动；
- `Start` / `Pause`：控制进度条动画；
- `Exit` / 窗口关闭 / `Esc`：正常退出，走 `AkieGUI_Exit()`；
- 窗口可缩放，画面按整数倍缩放并居中，保留 4:3 比例。

## 结构

| 文件 | 作用 |
|---|---|
| `akiegui_win32.h/.c` | Win32 窗口、GDI 显示、鼠标坐标映射、消息循环 |
| `akiegui_win32_memory.c` | Win32 malloc 内存后端 |
| `akiegui_win32_port.h` | Win32 临界区空实现和 `AkieGUI_HALT()` |
| `main_win32.c` | 示例界面、定时器动画、正常退出 |
| `CMakeLists.txt` | 独立 Win32 构建 |

## 渲染路径

```text
AkieGUI RGB565/ARGB8888 帧缓冲
  -> BGRA 画布
  -> StretchDIBits
  -> Win32 窗口
```

- 画布使用 `biHeight = -h`（自上而下），和 Win32 DIB 的 BGRA 顺序一致；
- 全帧和 `send_region` 局部刷新都会更新画布，并只让对应区域失效；
- `WM_PAINT` 只在失效区域重绘，黑边不拉伸。

## 输入路径

```text
WM_MOUSEMOVE / WM_LBUTTONDOWN / WM_LBUTTONUP
  -> 客户区坐标按 viewport 反算到帧缓冲坐标
  -> akiegui_touch_feed()
  -> AkieGUI_ProcessTouch()
```

`WM_LBUTTONDOWN` 时 `SetCapture`，抬起/失去捕获/失焦都会释放触摸状态。

## 退出

- `WM_CLOSE` 先调用 `AkieGUI_Exit()`（OnExit → 内部清理），再释放 Win32 画布；
- `AkieGUI_Exit()` 会释放帧缓冲和控件静态池，因此窗口关闭后不会再次绘制；
- `--smoke` 通过定时器发 `WM_CLOSE`，不改变正常退出路径。

## 限制

- 只支持默认 320x240、RGB565/ARGB8888，没有做多显示器/每显示器 DPI 适配；
- 没有 Direct3D/Direct2D 加速，适合桌面预览和交互验证；
- 中文字库仍未参与 Win32 构建，示例使用 ASCII；
- 输入只有鼠标左键，没有键盘/触控板手势。
