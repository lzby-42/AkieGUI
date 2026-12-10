/* 内存池回归测试：覆盖 Issue 0001 暴露的所有缺陷。 */
#include "akiegui.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define POOL_SIZE (64u * 1024u)

static uint8_t g_pool[POOL_SIZE + 64u] __attribute__((aligned(32)));
static uint8_t g_pool2[32u * 1024u + 64u] __attribute__((aligned(32)));
static int g_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            g_failures++;                                                    \
        }                                                                    \
    } while (0)

#define CHECK_ALIGNED(p) CHECK(((uintptr_t)(p) % (uintptr_t)AKIEGUI_MEM_ALIGN) == 0u)

static uint32_t g_lcg = 0x12345678u;
static uint32_t lcg_next(void) {
    g_lcg = g_lcg * 1664525u + 1013904223u;
    return g_lcg;
}

int main(void) {
    void *a, *b, *c, *d, *big, *p, *q;
    uint32_t initial_free;
    uint32_t free_after_a;
    uint32_t free_after_b;

    setvbuf(stdout, NULL, _IONBF, 0);

    /* ---- 0. 非法初始化不得改动状态 ---- */
    CHECK(AkieGUI_MemInit(NULL, POOL_SIZE) == -1);
    CHECK(AkieGUI_MemInit(g_pool, 0u) == -1);
    CHECK(AkieGUI_MemInit(g_pool, 40u) == -1);

    /* ---- 1. 非对齐池起始地址 ---- */
    CHECK(AkieGUI_MemInit(g_pool + 1u, POOL_SIZE) == 0);
    initial_free = AkieGUI_MemGetFree();
    CHECK(AkieGUI_MemGetUsed() == 0u);
    CHECK(initial_free >= POOL_SIZE - 64u);
    CHECK((initial_free % AKIEGUI_MEM_ALIGN) == 0u);

    /* 重复初始化必须失败，且不能清掉已有池 */
    CHECK(AkieGUI_MemInit(g_pool2, sizeof(g_pool2)) == -1);
    CHECK(AkieGUI_MemGetFree() == initial_free);
    CHECK(AkieGUI_MemGetUsed() == 0u);

    /* ---- 2. 连续分配（原缺陷：第二次就返回 NULL） ---- */
    a = AkieGUI_MemAlloc(100);
    CHECK(a != NULL);
    CHECK_ALIGNED(a);
    CHECK(AkieGUI_MemGetUsed() == 128u); /* 100 -> 32 字节对齐 = 128 */
    free_after_a = AkieGUI_MemGetFree();
    CHECK(free_after_a + AkieGUI_MemGetUsed() < initial_free); /* 至少消耗一个块头 */

    b = AkieGUI_MemAlloc(100);
    CHECK(b != NULL);
    CHECK(b != a);
    CHECK_ALIGNED(b);
    CHECK(AkieGUI_MemGetUsed() == 256u);

    c = AkieGUI_MemAlloc(64);
    CHECK(c != NULL);
    CHECK(c != a && c != b);
    CHECK(AkieGUI_MemGetUsed() == 320u);

    /* ---- 3. 释放 + 重用（原缺陷：释放后死循环） ---- */
    AkieGUI_MemFree(b);
    CHECK(AkieGUI_MemGetUsed() == 192u);
    free_after_b = AkieGUI_MemGetFree();
    CHECK(free_after_b >= 128u);

    d = AkieGUI_MemAlloc(200);
    CHECK(d != NULL);
    CHECK_ALIGNED(d);
    CHECK(AkieGUI_MemGetUsed() == 192u + 224u);

    /* 全部释放后必须完整合并回一个块 */
    AkieGUI_MemFree(a);
    AkieGUI_MemFree(c);
    AkieGUI_MemFree(d);
    CHECK(AkieGUI_MemGetUsed() == 0u);
    CHECK(AkieGUI_MemGetFree() == initial_free);

    /* ---- 4. 整池分配 / 超限 / 零长度 ---- */
    big = AkieGUI_MemAlloc(initial_free);
    CHECK(big != NULL);
    CHECK_ALIGNED(big);
    CHECK(AkieGUI_MemGetFree() == 0u);
    CHECK(AkieGUI_MemAlloc(1) == NULL);
    AkieGUI_MemFree(big);
    CHECK(AkieGUI_MemGetUsed() == 0u);
    CHECK(AkieGUI_MemGetFree() == initial_free);
    CHECK(AkieGUI_MemAlloc(initial_free + AKIEGUI_MEM_ALIGN) == NULL);
    CHECK(AkieGUI_MemAlloc(0u) == NULL);

    /* ---- 5. 对齐参数 ---- */
    a = AkieGUI_MemAllocAlign(100, 8u);
    b = AkieGUI_MemAllocAlign(100, 16u);
    c = AkieGUI_MemAllocAlign(100, 32u);
    CHECK(a != NULL && b != NULL && c != NULL);
    CHECK_ALIGNED(a);
    CHECK_ALIGNED(b);
    CHECK_ALIGNED(c);
    CHECK(a != b && b != c && a != c);
    CHECK(AkieGUI_MemAllocAlign(100, 64u) == NULL); /* 超出支持范围必须显式失败 */
    d = AkieGUI_MemAllocAlign(100, 3u);             /* 非 2 的幂回退默认值 */
    CHECK(d != NULL);
    CHECK_ALIGNED(d);
    AkieGUI_MemFree(d);
    AkieGUI_MemFree(a);
    AkieGUI_MemFree(b);
    AkieGUI_MemFree(c);
    CHECK(AkieGUI_MemGetUsed() == 0u);

    /* ---- 6. 二次释放 / 野指针 / 内部指针不得破坏链表 ---- */
    p = AkieGUI_MemAlloc(64);
    CHECK(p != NULL);
    AkieGUI_MemFree(p);
    AkieGUI_MemFree(p); /* 二次释放：只上报错误 */
    CHECK(AkieGUI_MemGetUsed() == 0u);

    {
        int local = 0;
        AkieGUI_MemFree(&local);                    /* 池外指针 */
        AkieGUI_MemFree((void *)(g_pool + 1000u));  /* 池内但非块首 */
        CHECK(AkieGUI_MemGetUsed() == 0u);
    }

    p = AkieGUI_MemAlloc(64);
    CHECK(p != NULL);
    AkieGUI_MemFree((uint8_t *)p + 8u); /* 内部指针：必须被忽略 */
    CHECK(AkieGUI_MemGetUsed() == 64u);
    AkieGUI_MemFree(p);
    CHECK(AkieGUI_MemGetUsed() == 0u);

    q = AkieGUI_MemCalloc(16u, 8u);
    CHECK(q != NULL);
    {
        uint8_t *bytes = (uint8_t *)q;
        int zero = 1;
        for (int i = 0; i < 128; ++i) {
            if (bytes[i] != 0) zero = 0;
        }
        CHECK(zero == 1);
    }
    AkieGUI_MemFree(q);
    CHECK(AkieGUI_MemCalloc(0xFFFFFFFFu, 2u) == NULL);

    /* ---- 7. 随机分配/释放压力 ---- */
    {
        enum { SLOTS = 64 };
        static void *slots[SLOTS];
        int i;
        for (i = 0; i < 2000; ++i) {
            uint32_t idx = lcg_next() % SLOTS;
            if (slots[idx] != NULL) {
                AkieGUI_MemFree(slots[idx]);
                slots[idx] = NULL;
            } else {
                uint32_t size = 1u + (lcg_next() % 512u);
                slots[idx] = AkieGUI_MemAlloc(size);
                CHECK(slots[idx] != NULL);
                if (slots[idx] != NULL) {
                    CHECK_ALIGNED(slots[idx]);
                }
            }
        }
        for (i = 0; i < SLOTS; ++i) {
            AkieGUI_MemFree(slots[i]);
            slots[i] = NULL;
        }
        CHECK(AkieGUI_MemGetUsed() == 0u);
        CHECK(AkieGUI_MemGetFree() == initial_free);
    }

    if (g_failures == 0) {
        printf("test_memory: OK (initial_free=%u)\n", (unsigned)initial_free);
    }
    return g_failures == 0 ? 0 : 1;
}
