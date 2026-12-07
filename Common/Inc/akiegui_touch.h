/* ============= akiegui_touch.h ============= */
/*
 * AkieGUI - 嵌入式极简图形库
 * Copyright (C) 2026 雪琳Sherlyn (Xuelin-Sherlyn)
 *
 * 触摸接口头文件
 *
 * 许可证: Apache 2.0
 * 联系方式: xuelin-sherlyn@outlook.com
 * B站: https://space.bilibili.com/1815675515
 */
#ifndef __AKIEGUI_TOUCH_H__
#define __AKIEGUI_TOUCH_H__

#include "akiegui.h"

/* 平台层读取当前触摸状态 */
void akiegui_touch_read(uint16_t *x, uint16_t *y, uint8_t *pressed);

/* 平台层注入触摸状态（Win32/Linux/SDL 等宿主使用） */
void akiegui_touch_feed(uint16_t x, uint16_t y, uint8_t pressed);

#endif /* __AKIEGUI_TOUCH_H__ */
