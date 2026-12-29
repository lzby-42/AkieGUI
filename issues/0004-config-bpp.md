# Issue 0004：LCD 配置宏不可覆盖，24bpp 静默损坏（P0）

- **状态**：FIXED（`fix/review-p0`）
- **上游 issue**：[#10](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/10)（OPEN）
- **严重度**：P0（库无法被多配置工程复用；24bpp 打开即越界）
- **组件**：`akiegui_config.h`、`Common/Inc/akiegui_color.h`

## 现象

1. `AkieGUI_LCD_WIDTH/HEIGHT/BPP` 没有 `#ifndef` 保护，命令行
   `-DAkieGUI_LCD_BPP=32` 实测仍然得到 16（头文件里的 `#define` 覆盖了命令行定义），
   与 `akiegui_config.h` 注释“所有配置项都提供默认值，用户可自行覆盖”矛盾。
2. `akiegui_color.h` 与 `akiegui_draw.c` 声明支持 24bpp，但绘制代码把 24bpp
   帧缓冲当 `uint32_t*` 写，索引 stride 错误，打开 24bpp 会越界 33%。

## 测试证据（修复前）

```text
# 修复前（git show HEAD:akiegui_config.h）：
$ gcc -DAkieGUI_LCD_BPP=32 -E -dM config_24_probe.c | findstr /C:"AkieGUI_LCD_BPP"
#define AkieGUI_LCD_BPP 16        <- 命令行覆盖被头文件忽略
```

## 修复

- 所有配置宏统一为全大写 `AKIEGUI_*`（保留旧驼峰宏名兼容别名），并加 `#ifndef` 保护；
- 统一像素写入辅助 `akiegui_fb_put_pixel()`，补齐 24bpp 的 3 字节小端 BGR 步进实现（`akiegui_draw.c`、`akiegui_image.c`、`akiegui_win32.c`），开放 16/24/32bpp；
- 编译期校验：宽高必须 >0，BPP 只允许 16/24/32，非法值（如 8bpp）编译期 `#error` 拒绝；
- 增加配置覆盖测试：
  - 默认配置：320×240/16bpp，`sizeof(akiegui_color_t)==2`；
  - `-DAKIEGUI_LCD_WIDTH=64 -DAKIEGUI_LCD_HEIGHT=32 -DAKIEGUI_LCD_BPP=24`：验证 3 字节步进与不越界；
  - `-DAKIEGUI_LCD_WIDTH=128 -DAKIEGUI_LCD_HEIGHT=64 -DAKIEGUI_LCD_BPP=32`：帧缓冲大小/颜色类型/绘制全部按 32bpp 工作；
  - `-DAKIEGUI_LCD_BPP=8` 必须编译失败。

## 验收

```text
test_config: OK
test_config_24: OK
test_config_override: OK
config_invalid_bpp_rejected: PASS (expected compile failure)
```