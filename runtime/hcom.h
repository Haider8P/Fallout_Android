/* Host-implemented COM objects exposed to the guest (DirectInput,
 * DirectSound). Guest object layout: { vtable, refcount, host slot, 0 }. */
#pragma once
#include "rt.h"

typedef struct {
    const char *name;
    uint32_t vtbl;
} HComClass;

static inline void hcom_class_init(HComClass *k, const char *name, const ShimFn *fns, int n) {
    k->name = name;
    k->vtbl = gmalloc(4 * n);
    for (int i = 0; i < n; i++) {
        char *buf = malloc(64);
        snprintf(buf, 64, "%s#%d", name, i);
        M32(k->vtbl + 4 * i) = rt_thunk(fns[i], buf);
    }
}

#define HCOM_MAX 4096
extern void *g_hcom_slots[HCOM_MAX];

/* Objects are created and released from several guest threads (the game's
 * sound thread, Bink's audio threads): slot claims and reference counts are
 * atomic. A dead object's 16 bytes are never freed, so a late AddRef/Release
 * on it (an extra Release, or a count that a race lost) cannot write into a
 * free heap block; it is logged instead. Its host slot is cleared. */
#define HCOM_DEAD 0xDEADC0DEu
static inline uint32_t *hcom_ref(uint32_t g) { return (uint32_t *)(MEM + g + 4); }

static inline uint32_t hcom_new(HComClass *k, void *host) {
    uint32_t g = gmalloc(16);
    int slot = -1;
    for (int i = 1; i < HCOM_MAX && slot < 0; i++) {
        void *expect = NULL;
        if (!__atomic_load_n(&g_hcom_slots[i], __ATOMIC_RELAXED) &&
            __atomic_compare_exchange_n(&g_hcom_slots[i], &expect, host ? host : (void *)1, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
            slot = i;
    }
    if (slot < 0) rt_fatal("out of host COM slots");
    M32(g) = k->vtbl;
    M32(g + 4) = 1;
    M32(g + 8) = (uint32_t)slot;
    M32(g + 12) = 0;
    return g;
}

/* (void *)1 marks a claimed slot whose object has no host state */
static inline void *hcom_host(uint32_t g) {
    void *h = g ? __atomic_load_n(&g_hcom_slots[M32(g + 8)], __ATOMIC_ACQUIRE) : NULL;
    return h == (void *)1 ? NULL : h;
}

/* AddRef/Release helpers; release returns 1 when the object died. */
static inline uint32_t hcom_addref(uint32_t g) {
    if (M32(g + 12) == HCOM_DEAD) { LOG("hcom: AddRef on a dead object %08x (vtbl %08x)", g, M32(g)); return 0; }
    return __atomic_add_fetch(hcom_ref(g), 1, __ATOMIC_ACQ_REL);
}
static inline int hcom_release(uint32_t g, uint32_t *left) {
    if (M32(g + 12) == HCOM_DEAD) {
        LOG("hcom: Release on a dead object %08x (vtbl %08x)", g, M32(g));
        if (left) *left = 0;
        return 0;
    }
    uint32_t r = __atomic_sub_fetch(hcom_ref(g), 1, __ATOMIC_ACQ_REL);
    if (left) *left = r;
    if (r == 0) {
        uint32_t slot = M32(g + 8);
        M32(g + 12) = HCOM_DEAD;
        M32(g + 8) = 0;  /* slot 0 is never used: hcom_host returns NULL */
        __atomic_store_n(&g_hcom_slots[slot], NULL, __ATOMIC_RELEASE);
        return 1;
    }
    return 0;
}

static inline int guid_eq(uint32_t g, const uint8_t *ref) { return memcmp(MEM + g, ref, 16) == 0; }

#define E_NOINTERFACE_ 0x80004002u
#define E_NOTIMPL_ 0x80004001u
#define E_FAIL_ 0x80004005u
