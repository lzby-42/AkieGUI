# Issue 0002：绘制没有裁剪，公开 API 可写越帧缓冲（P0）

- **状态**：FIXED（`fix/review-p0`，见文末验收记录）
- **上游 issue**：[#8](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/8)（OPEN）
- **严重度**：P0（内存破坏；贴边控件必现）
- **组件**：`Common/Src/akiegui_draw.c`、`Widget/Image/akiegui_image.c`、
  `Widget/akiegui_widget.c`、`Core/Inc/akiegui_core.h`

## 现象

`akiegui_draw_rect` / `akiegui_draw_char` / `akiegui_draw_string` /
`akiegui_draw_chinese_char` 都没有做“右下边界”裁剪：
- 矩形完全按 `w/h` 写，`x+w > fb_width`、`y+h > fb_height` 时越界；
- 字符只检查左上角 `x<width && y<height`，不检查 `x+Width`、`y+Height`；
- 控件层 `Widget_RedrawDirtyRegion` 直接按控件整个矩形绘制，绘制阶段就已经踩内存；
- Image 控件同样没有裁剪。

## 测试证据（修复前）

320×240 RGB565 帧缓冲后接哨兵区（`0xAAAA`），统计越界写入的哨兵字节：

```text
draw_rect(310,238,40,20)         -> 越界写入 750 像素
draw_rect(...) 且行回绕： (319,238) 写入后 (0,239) 也被写成 0xF800
draw_string(300,232,"WWWW",8x16) -> 越界写入 46 像素
button(300,220,100,60) 经 Widget -> 越界写入 4080 像素
```

## 修复

- 新增内部 `akiegui_clip_rect()`，矩形绘制先裁剪到帧缓冲；
- 字符/中文绘制按可见行数、列数裁剪，不读取不可见字形行；
- 中文查表在读取字模前检查 `Table_Rows` 边界；
- Image 不缩放/缩放两条路径都把目标矩形裁剪到屏幕内；
- 缩放改为整数步进（顺带移除 float 除零和软浮点开销）；
- `AkieGUI_RestoreBackgroundArea` 补头文件声明并裁剪到屏幕；
- `AkieGUI_Commit` 增加空指针/未注册 `send_frame` 的保护；
- `AkieGUI_CommitRegion` 修复 `void*` 算术，改用 `uint8_t*`。

## 验收

新增 `tests/test_draw.c`，覆盖：

- 矩形右下越界、完全屏外、零宽高；
- 字符贴右下角、字符串贴底边（检查无行回绕、哨兵不变）；
- 图片不缩放/缩放贴边；
- `CommitRegion` 越界参数被裁剪（300,230,100,100 → 20×10）；
- `RestoreBackgroundArea` 越界参数被裁剪。

```text
test_draw: OK
```

旧实现下该测试在第一个用例即报告越界写入并崩溃。