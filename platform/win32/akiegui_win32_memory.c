/* ============= akiegui_win32_memory.c ============= */
/*
 * AkieGUI Win32 内存后端
 *
 * 用 malloc 实现 AkieGUI 的内存 API，替代 MCU 的静态内存池。
 * 只服务 Win32 宿主，不改变库自带的内存池。
 */
#include "akiegui_memory.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    void *raw;
    uint32_t size;
} Win32MemHeader;

static uint32_t g_used = 0;

static void *win32_alloc(uint32_t size, uint32_t align) {
    if (size == 0) {
        return NULL;
    }
    if (align == 0 || (align & (align - 1)) != 0) {
        align = AkieGUI_ALIGN;
    }
    if (align < 8) {
        align = 8;   /* 保证 header 能放下 */
    }

    size_t total = sizeof(Win32MemHeader) + (size_t)align - 1u + (size_t)size;
    void *raw = malloc(total);
    if (!raw) {
        return NULL;
    }

    uintptr_t start = (uintptr_t)raw + sizeof(Win32MemHeader);
    uintptr_t aligned = (start + align - 1u) & ~(uintptr_t)(align - 1u);

    Win32MemHeader *hdr = (Win32MemHeader *)(aligned - sizeof(Win32MemHeader));
    hdr->raw = raw;
    hdr->size = size;

    g_used += size;
    return (void *)aligned;
}

int AkieGUI_MemInit(void *start, uint32_t size) {
    (void)start;
    (void)size;
    g_used = 0;
    return 0;
}

void *AkieGUI_MemAlloc(uint32_t size) {
    return win32_alloc(size, AkieGUI_ALIGN);
}

void *AkieGUI_MemAllocAlign(uint32_t size, uint32_t align) {
    return win32_alloc(size, align);
}

void *AkieGUI_MemCalloc(uint32_t nmemb, uint32_t size) {
    if (size != 0 && nmemb > (UINT32_MAX / size)) {
        return NULL;
    }

    uint32_t total = nmemb * size;
    void *ptr = win32_alloc(total, AkieGUI_ALIGN);
    if (ptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void AkieGUI_MemFree(void *ptr) {
    if (!ptr) {
        return;
    }

    Win32MemHeader *hdr = (Win32MemHeader *)((uintptr_t)ptr - sizeof(Win32MemHeader));
    if (hdr->size <= g_used) {
        g_used -= hdr->size;
    }
    free(hdr->raw);
}

uint32_t AkieGUI_MemGetFree(void) {
    return UINT32_MAX - g_used;
}

uint32_t AkieGUI_MemGetUsed(void) {
    return g_used;
}
