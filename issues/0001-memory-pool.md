# Issue 0001：内存池在第一次分配后失效（P0）

- **状态**：FIXED（fork）；上游 [#7](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/7) 已关闭
  （PR #6 修复主要症状，剩余问题见 [0005](0005-memory-pool-remaining.md) / 上游 #11）
- **严重度**：P0（会导致停机、死循环、内存破坏）
- **组件**：`Core/Src/akiegui_memory.c`、`Core/Inc/akiegui_memory.h`
- **发现方式**：代码审查 + 主机端可复现测试（GCC 14.2 / MinGW-w64，-O0 -g）

## 现象

AkieGUI 宣称“内置内存池、零 malloc、静态分配”，但该内存池实际不可用：

1. 64 KiB 内存池中，**只有第一次 `AkieGUI_MemAlloc()` 成功**，之后所有分配返回
   `NULL`，即使 `AkieGUI_MemGetFree()` 仍报告 65400 字节空闲。
2. `AkieGUI_MemFree()` 之后再次分配会**死循环**（空闲链表自环）。
3. 在 64 位主机上，`AkieGUI_MemAllocAlign()` 直接 **SIGSEGV**（指针被按 32 位
   掩码截断）。
4. 由此推导：开启双缓冲时 `AkieGUI_FBInit()` 的第二次分配必然失败，触发
   `AkieGUI_FatalError()` → `AkieGUI_HALT()`；`AkieGUI_BackupBackground()`
   （`Widget_Move` 依赖）同样必然停机。

## 测试证据（可复现）

测试方式：用 `-include tests/host/akiegui_host_port.h` 把临界区退化为空操作，
直接链接库自带 `Core/Src/akiegui_memory.c`，用 64 KiB 静态池。

### 证据 1：一次分配后池失效

```text
MemInit rc=0
A=MemAlloc(100)  = 00007ff6c0c56060  free=65400 used=136
B=MemAlloc(100)  = 0000000000000000
C=MemAlloc(64)   = 0000000000000000
```

### 证据 2：释放后死循环（5000 ms 未返回，被强制杀死）

```text
after free A: free=65536 used=0 (pool is 64 KiB)
D=MemAlloc(100) ...
STATUS: HUNG (killed after 5000 ms)
```

### 证据 3：64 位主机段错误（gdb）

```text
Thread 1 received signal SIGSEGV, Segmentation fault.
0x00007ff795331759 in AkieGUI_MemAllocAlign (size=112, align=16)
    at Core/Src/akiegui_memory.c:158
158             new_block->size = size;
#1  AkieGUI_MemAlloc (size=100)
#2  main ()
```

## 根因

1. `akiegui_memory.c:149` 对齐掩码使用 32 位 int：
   `~ (align - 1)` 会把 64 位指针高 32 位清零（`~` 的结果是 int）。
2. `akiegui_memory.c:174-178` 先执行 `curr->size = size`，再判断
   `curr->size > size + ...`，分割分支条件恒为假：
   **分割代码是死代码**，剩余空间既不分割也不回收；同时 `offset==0` 路径不把
   当前块从空闲链表移除，导致空闲链表头永远指向已用块。
3. `akiegui_memory.c:271-273` 释放时把块插到链表头，而链表头已经是该块
   （第 2 条导致），形成 `block->next == block` 自环。
4. `akiegui_memory.c:164` 对齐分支的剩余大小计算在 `offset < sizeof(header)`
   时下溢为接近 4 GiB 的“空闲块”。
5. FreeRTOS 分支的 `#ifdef xPortGetFreeHeapSize` 永远为假（它是函数不是宏）；
   `MemFree` 无条件读取 `p[-1]` 作为对齐偏移，未写入偏移时会读到堆元数据。

## 影响

- 双缓冲、`AkieGUI_BackupBackground`、`Widget_Move`、任何用户自定义的
  `AkieGUI_MemAlloc` 调用都会失败/停机/死循环。
- 桌面/win32 后端各自复制了一套 malloc 内存后端来绕开本缺陷
  （见 `platform/desktop/akiegui_desktop_memory.c` 注释），导致 MCU 内存池
  路径从未在主机测试中覆盖。

## 修复方案

重写裸机内存池（保持 API 不变）：

- 统一 32 字节块对齐：块头固定 32 字节，所有块地址按 32 字节对齐，
  返回指针天然对齐（DMA 需要的 32 字节对齐成立），消除 64 位掩码问题。
- 空闲链表按地址排序，分配时摘除、切分；释放时按地址插入并与前后相邻块合并。
- 增加池范围/魔数/尺寸校验，二次释放/野指针释放只上报错误，不破坏链表。
- `MemInit` 把用户池起始地址向上对齐；重复初始化返回错误；`MemCalloc` 增加溢出检查。
- FreeRTOS 分支改为“始终在返回指针前保存分配头”，`MemFree` 不再猜测偏移量。
- `MemAllocAlign` 明确支持 `align <= 32`（库内唯一需求是帧缓冲的 32 字节对齐），
  更大对齐返回 `NULL` 并上报 `AKIEGUI_ERR_PARAM`。

## 验收标准

- 主机测试 `tests/test_memory.c` 覆盖：连续分配、释放重用、相邻块合并、整池分配、
  对齐、二次释放、野指针、非法对齐、重复初始化、随机分配/释放压力。
- `tests/test_fb.c`：`FBInit()` 后还能继续分配（原缺陷下必然失败）。
- `tests/test_fb_double.c`：双缓冲初始化成功且 `fb1 != fb2`，`SwapBuffer` 生效。
- 不改变公开 API 行为（除重复 `MemInit` 由静默成功改为返回错误）。

## 上游同步（2026-12-10）

在合并上游 master `1f3cb33f`（PR #6 `eaccff5e`）时复核本 issue：

- ✅ “只能分配一次”已修复（连续 3 次 `MemAlloc(100)` 均成功）；
- ✅ “释放后死循环”已修复；
- ✅ 裸机 64 位对齐已修复（`AkieGUI_ALIGN_UP` 使用 `uintptr_t` 掩码）；
- ⚠️ 仍存在对齐填充/块头记账未完全回收、无相邻块合并、FreeRTOS 分支
  `p[-1]`/32 位掩码等问题 → 已同步为上游 #11，本地见 [0005](0005-memory-pool-remaining.md)。

上游 #7 已关闭；fork 仍保留完整内存池重写。

## 修复记录

- 重写 `Core/Src/akiegui_memory.c` / `Core/Inc/akiegui_memory.h`：
  32 字节统一对齐、32 字节块头、地址有序空闲链表、分配切分、释放合并、
  池范围/魔数校验、FreeRTOS 分配头、`MemCalloc` 溢出检查；
- `MemInit` 对非对齐起始地址自动上对齐，重复初始化返回 `-1`；
- `MemAllocAlign` 明确支持 `align <= 32`，超出范围返回 `NULL` 并上报错误；
- 新增主机测试：`tests/test_memory.c`、`tests/test_fb.c`、`tests/test_fb_double.c`；
- 验证：`pwsh tests/run_tests.ps1` 全部通过（含双缓冲、备份背景第二次分配）。
