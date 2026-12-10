# Issue 0003：移植层硬编码 STM32H7，与“高可移植”承诺不符（P0）

- **状态**：FIXED（`fix/review-p0`）
- **上游 issue**：[#9](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/9)（OPEN）
- **严重度**：P0（非 STM32H7 的 Cortex-M 直接编译失败；违背 README 的平台承诺）
- **组件**：`Common/Inc/akiegui_port.h`

## 现象

```c
#elif defined(__ARM_ARCH_7EM__) || ...   /* 所有 Cortex-M */
    #include "stm32h7xx.h"               /* 但只有 STM32H7 有 CMSIS 头 */
```

- RP2350（Cortex-M33）、STM32F1/F4/G0 等目标都会尝试包含 STM32H7 的 CMSIS 头，
  在非 H7 工程中直接编译失败；
- ESP32（Xtensa/RISC-V）不在 `__ARM_ARCH` 分支内，需要用户自己实现 4 个宏；
- README 宣称支持 STM32/RP2350/ESP32（`readme.md:11`、`readme.md:40`）；
- 非 ARM 主机上仅 `#include "akiegui.h"` 就会触发
  `akiegui_port.h:60` 的 `#error`（本项目主机测试必须靠 `-include` 注入端口宏）。

附带缺陷：`AkieGUI_EXIT_CRITICAL` 在恢复 PRIMASK 后又无条件
`AkieGUI_ENABLE_IRQ()`，会覆盖调用者保存的中断状态，嵌套临界区/中断上下文不安全。

## 测试证据（修复前）

```text
gcc -std=c11 -I<repo> ... -c check_header.c
akiegui_port.h:60:6: error: #error "AkieGUI: Please implement AkieGUI_GET_PRIMASK..."
```

## 修复

- 删除 `#include "stm32h7xx.h"`，不再依赖任何厂商头文件；
- Cortex-M（GCC/Clang `__ARM_ARCH`）用内联汇编实现 PRIMASK 读写与
  `cpsid i`/`cpsie i`；
- RISC-V 保留 mstatus 实现；
- 允许用户预先定义 4 个宏覆盖（桌面/测试端口继续用 `-include` 注入）；
- `AkieGUI_EXIT_CRITICAL` 只恢复保存的 PRIMASK，不再无条件开中断；
- HALT 改用内联汇编 `wfi`（ARM/RISC-V），不再依赖 CMSIS 的 `__WFI()`。

## 验收

- 全仓 `grep stm32h7xx` 为空；
- 主机测试（`-include host port`）全部通过；
- `arm-none-eabi-gcc -mcpu=cortex-m0/-m4/-m33 -mthumb -c` 编译
  `tests/port/arm_compile_check.c` 成功（不需要 STM32 头文件）。