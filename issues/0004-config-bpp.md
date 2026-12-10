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

- 所有 LCD 参数宏加 `#ifndef` 保护；
- 编译期校验：宽高必须 >0，BPP 只允许 16/32；
  24bpp 用明确的 `#error` 拒绝（不再“能编译但画错/越界”），文档注明暂不支持；
- 增加配置覆盖测试：
  - 默认配置：320×240/16bpp，`sizeof(akiegui_color_t)==2`；
  - `-DAKIEGUI_LCD_WIDTH=128 -D...HEIGHT=64 -D...BPP=32`：
    帧缓冲大小/颜色类型/绘制全部按 32bpp 工作；
  - `-DAKIEGUI_LCD_BPP=24` 必须编译失败（CTest `WILL_FAIL`）。

## 验收

```text
test_config: OK
test_config_override: OK
config_24_rejected: PASS (expected compile failure)
```