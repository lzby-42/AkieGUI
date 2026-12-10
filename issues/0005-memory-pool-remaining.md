# Issue 0005：PR #6 之后仍存在的内存池缺陷（P1）

- **状态**：FIXED（fork 已用内存池重写覆盖）；上游 **OPEN**
- **上游 issue**：https://github.com/Xuelin-Sherlyn/AkieGUI/issues/11
- **关联**：0001（上游 #7，已由 PR #6 修复主要症状）
- **验证版本**：上游 master `1f3cb33f`（PR #6 `eaccff5e`）
- **环境**：Windows 11 + GCC 14.2（MinGW-w64），64 位主机，64 KiB 静态池

## 背景

上游 master 已修复原 #7 的“只能分配一次 / 释放后死循环 / 裸机 64 位对齐”问题，
但复核后仍有以下缺陷。

## 证据 1：分配/释放后记账不归零

```text
init rc=0
initial free=65600 used=0
A=MemAlloc(100)  free=65440 used=160
B=MemAlloc(100)  free=65280 used=320
C=MemAlloc(64)   free=65168 used=432
MemFree(A)       free=65304 used=296
D=MemAlloc(100)  free=65168 used=432
free A/B/C/D     free=65528 used=72   <- 初始 free=65600
```

全部释放后 `used` 应为 0、`free` 应回到初始值，但 72 字节未恢复；
空闲链表按头部插入、没有相邻块合并，长期运行会碎片化。

## 证据 2：FreeRTOS 分支

- `Core/Src/akiegui_memory.c:109`：
  ```c
  uintptr_t aligned = (addr + align - 1) & ~(align - 1);
  ```
  `align` 是 `uint32_t`，`~(align - 1)` 在 64 位宿主上是 32 位掩码，指针高 32 位会被清零。
- `AkieGUI_MemFree` 的 FreeRTOS 分支无条件读取 `p[-1]` 作为对齐偏移：
  ```c
  uintptr_t offset = p[-1];
  if (offset > 0 && offset < 1024) orig = (uintptr_t)ptr - offset;
  ```
  若分配时指针本来对齐（没有写入偏移），读到的是堆元数据，可能 `vPortFree` 错误地址。

## 其他

- `AkieGUI_MemCalloc(nmemb, size)` 直接 `nmemb * size`，无溢出检查；
- 第二次 `AkieGUI_MemInit` 静默返回 0，新的池不会生效。

## fork 中的处理

fork 的 `Core/Src/akiegui_memory.c` 已重写：

- 统一 32 字节块头/对齐，返回指针天然满足 DMA 对齐；
- 空闲链表按地址有序，释放时与前后块合并；
- 释放/野指针做范围与魔数校验；
- FreeRTOS 模式始终在返回指针前保存分配头，`MemFree` 不再猜测偏移；
- `MemCalloc` 溢出检查；重复初始化返回错误。

验证：`tests/test_memory.c`、`tests/test_fb.c`、`tests/test_fb_double.c` 全部通过。
