# AkieGUI 审查问题跟踪

本目录记录审查中发现的问题、复现证据与修复状态，并与上游 GitHub issue 对应。

- 本地修复分支：`fix/review-p0`
- 本地 fork：https://github.com/lzby-42/AkieGUI
- 上游仓库：https://github.com/Xuelin-Sherlyn/AkieGUI
- fork master 已合并上游 master `1f3cb33`（PR #6）的内容

| 编号 | 标题 | 本地（fork） | 上游 issue |
|------|------|--------------|------------|
| [0001](0001-memory-pool.md) | 内存池：单次分配后失效 / 释放后死循环 / 64 位段错误 | FIXED | [#7](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/7) CLOSED（PR #6 已修复主要症状） |
| [0005](0005-memory-pool-remaining.md) | PR #6 后剩余内存问题：记账不归零、无合并、FreeRTOS 对齐/释放 | FIXED（fork 重写覆盖） | [#11](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/11) OPEN |
| [0002](0002-draw-clipping.md) | 绘制无裁剪：公开 API 可越界写 | FIXED | [#8](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/8) OPEN |
| [0003](0003-port-layer.md) | 移植层硬编码 STM32H7，与“高可移植”承诺不符 | FIXED | [#9](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/9) OPEN |
| [0004](0004-config-bpp.md) | LCD 配置宏不可覆盖，24bpp 静默损坏 | FIXED | [#10](https://github.com/Xuelin-Sherlyn/AkieGUI/issues/10) OPEN |

> 说明：fork 的修复尚未合并回上游；上游 issue #8～#11 仍为 OPEN。
> 2026-12-10 已在 fork 中合并上游 master，后续可据此向上游提交 PR。

---

记录/整理：量子白羊 <2829478110@qq.com>
