# AkieGUI 审查问题跟踪

本目录记录代码审查中发现的问题、复现证据与修复状态。问题按优先级编号，
修复在 `fix/review-p0` 分支上进行，不合并到 master。

| 编号 | 标题 | 严重度 | 状态 |
|------|------|--------|------|
| [0001](0001-memory-pool.md) | 内存池：单次分配后失效 / 释放后死循环 / 64 位段错误 | P0 | FIXED |
| [0002](0002-draw-clipping.md) | 绘制无裁剪：公开 API 可越界写 | P0 | FIXED |
| [0003](0003-port-layer.md) | 移植层硬编码 STM32H7，与“高可移植”承诺不符 | P0 | FIXED |
| [0004](0004-config-bpp.md) | LCD 配置宏不可覆盖，24bpp 静默损坏 | P0 | FIXED |

> 说明：当前环境未登录 GitHub CLI（`gh auth status` 未认证），因此问题先以
> 仓库内 Markdown 记录；登录后可逐条转为 GitHub Issue（正文可直接复制）。

---

记录/整理：量子白羊 <2829478110@qq.com>
