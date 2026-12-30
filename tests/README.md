# 主机端测试

在 PC 上用 GCC/Clang 直接编译库源码（不经过任何平台后端），用
`tests/host/akiegui_host_port.h` 把 MCU 临界区替换为空操作。

```powershell
cmake -S tests -B build-tests -G Ninja
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

当前覆盖：

| 测试 | 内容 |
|------|------|
| `test_memory` | 内存池：分配/释放/重用/合并/对齐/整池/二次释放/野指针/压力 |
| `test_error` | 默认精简模式（`AKIEGUI_ERROR_TRACE=0`）OnError 回调与状态更新 |
| `test_error_trace` | 追踪模式（`-DAKIEGUI_ERROR_TRACE=1`）源码文件/行号/函数名捕获 |
| `test_draw` | 绘制裁剪、中文字库 GBK 查表绘制、自定义裁剪区 |
| `test_zorder` | DWM Z 序有序链表、脏矩形自底向上合成、HitTest |
| `test_fb` | 单缓冲 `FBInit` 后内存池仍可继续分配、`BackupBackground`、`Commit` |
| `test_fb_double` | 双缓冲初始化、`fb1 != fb2`、`SwapBuffer`、`CommitRegion` |
| `test_config` | 默认 320×240/16bpp 配置 |
| `test_config_24` | `-DAKIEGUI_LCD_WIDTH/HEIGHT/BPP` 覆盖为 64×32/24bpp（3 字节 BGR 步进） |
| `test_config_override` | `-DAKIEGUI_LCD_WIDTH/HEIGHT/BPP` 覆盖为 128×64/32bpp |
| `config_invalid_bpp_rejected` | 非法 BPP（如 `-DAKIEGUI_LCD_BPP=8`）必须编译失败 |
| C++ 头文件检查 | `g++ -std=c++11` 编译 `tests/cpp_compile_check.cpp` |

ARM 移植层编译检查：

```powershell
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -std=c11 -Os -I. -ICore/Inc \
  -ICommon/Inc -IWidget -IWidget/Button -IWidget/Label -IWidget/Image \
  -IWidget/Progress -IFonts -c tests/port/arm_compile_check.c -o build-tests/port_m4.o
```

---

维护（本仓库测试部分）：量子白羊 <2829478110@qq.com>