/* A silent DirectShow filter graph (Fallout 3 music). The game builds a graph
 * from its own source filter and drives it through IGraphBuilder,
 * IMediaControl, IMediaPosition, IBasicAudio and IMediaEvent. Without a graph
 * it retries every track and leaks a few event handles each time. This graph
 * accepts everything and plays nothing: a track "lasts" DS_TRACK_SECONDS,
 * then IMediaEvent reports EC_COMPLETE so the game moves to the next one. */
#include "hcom.h"
#include <string.h>
#include <time.h>

#define DS_TRACK_SECONDS 150.0
#define E_ABORT_ 0x80004004u

typedef struct {
    int running;
    double pos;        /* seconds played before the current run */
    uint64_t run_ns;   /* when the current run started */
    int completed;     /* EC_COMPLETE delivered */
    int32_t volume;
} Graph;

static uint64_t ds_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static double g_pos(Graph *g) {
    double p = g->pos + (g->running ? (double)(ds_now_ns() - g->run_ns) / 1e9 : 0.0);
    return p > DS_TRACK_SECONDS ? DS_TRACK_SECONDS : p;
}

#define GUIDB(a, b, c_, d0, d1, d2, d3, d4, d5, d6, d7)                                                   \
    {(a) & 0xFF, ((a) >> 8) & 0xFF, ((a) >> 16) & 0xFF, ((a) >> 24) & 0xFF, (b) & 0xFF, ((b) >> 8) & 0xFF, \
     (c_) & 0xFF, ((c_) >> 8) & 0xFF, d0, d1, d2, d3, d4, d5, d6, d7}
static const uint8_t CLSID_FilterGraph[16] = GUIDB(0xe436ebb3u, 0x524f, 0x11ce, 0x9f, 0x53, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IUnknown[16] = GUIDB(0, 0, 0, 0xc0, 0, 0, 0, 0, 0, 0, 0x46);
static const uint8_t IID_IFilterGraph[16] = GUIDB(0x56a8689fu, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IGraphBuilder[16] = GUIDB(0x56a868a9u, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IMediaControl[16] = GUIDB(0x56a868b1u, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IMediaPosition[16] = GUIDB(0x56a868b2u, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IBasicAudio[16] = GUIDB(0x56a868b3u, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IMediaEvent[16] = GUIDB(0x56a868b6u, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);
static const uint8_t IID_IMediaEventEx[16] = GUIDB(0x56a868c0u, 0x0ad4, 0x11ce, 0xb0, 0x3a, 0x00, 0x20, 0xaf, 0x0b, 0xa7, 0x70);

static HComClass k_gb, k_mc, k_mp, k_ba, k_me;
#define G ((Graph *)hcom_host(ARG(0)))

static uint32_t ds_query(Graph *g, uint32_t iid) {
    HComClass *k = NULL;
    if (guid_eq(iid, IID_IUnknown) || guid_eq(iid, IID_IFilterGraph) || guid_eq(iid, IID_IGraphBuilder)) k = &k_gb;
    else if (guid_eq(iid, IID_IMediaControl)) k = &k_mc;
    else if (guid_eq(iid, IID_IMediaPosition)) k = &k_mp;
    else if (guid_eq(iid, IID_IBasicAudio)) k = &k_ba;
    else if (guid_eq(iid, IID_IMediaEvent) || guid_eq(iid, IID_IMediaEventEx)) k = &k_me;
    return k ? hcom_new(k, g) : 0;
}

/* IUnknown, shared by every interface */
SHIM(ds_QueryInterface) {
    uint32_t o = ds_query(G, ARG(1));
    if (ARG(2)) M32(ARG(2)) = o;
    RET(o ? 0 : E_NOINTERFACE_, 3);
}
SHIM(ds_AddRef) { RET(hcom_addref(ARG(0)), 1); }
SHIM(ds_Release) {
    uint32_t left;
    hcom_release(ARG(0), &left);  /* the small Graph state is left behind */
    RET(left, 1);
}
/* stubs by stack argument count (this excluded) */
SHIM(ds_ok0) { RET(0, 1); }
SHIM(ds_ok1) { RET(0, 2); }
SHIM(ds_ok2) { RET(0, 3); }
SHIM(ds_ok3) { RET(0, 4); }
SHIM(ds_ni1) { RET(E_NOTIMPL_, 2); }
SHIM(ds_ni2) { RET(E_NOTIMPL_, 3); }
SHIM(ds_ni3) { RET(E_NOTIMPL_, 4); }
SHIM(ds_ni5) { RET(E_NOTIMPL_, 6); }
SHIM(ds_ni8) { RET(E_NOTIMPL_, 9); }
SHIM(ds_zero1) { if (ARG(1)) M32(ARG(1)) = 0; RET(0, 2); }

/* IDispatch slots 3..6 */
#define DISPATCH shim_ds_zero1, shim_ds_ni3, shim_ds_ni5, shim_ds_ni8

/* IFilterGraph + IGraphBuilder */
static const ShimFn k_gb_fns[] = {
    shim_ds_QueryInterface, shim_ds_AddRef, shim_ds_Release,
    shim_ds_ok2 /* AddFilter */, shim_ds_ok1 /* RemoveFilter */, shim_ds_ni1 /* EnumFilters */,
    shim_ds_ni2 /* FindFilterByName */, shim_ds_ok3 /* ConnectDirect */, shim_ds_ok1 /* Reconnect */,
    shim_ds_ok1 /* Disconnect */, shim_ds_ok0 /* SetDefaultSyncSource */,
    shim_ds_ok2 /* Connect */, shim_ds_ok1 /* Render */, shim_ds_ok2 /* RenderFile */,
    shim_ds_ni3 /* AddSourceFilter */, shim_ds_ok1 /* SetLogFile */, shim_ds_ok0 /* Abort */,
    shim_ds_ok0 /* ShouldOperationContinue */,
};

/* IMediaControl */
SHIM(mc_Run) {
    Graph *g = G;
    if (!g->running) { g->running = 1; g->run_ns = ds_now_ns(); }
    RET(0, 1);
}
static void ds_halt(Graph *g) {
    if (g->running) { g->pos = g_pos(g); g->running = 0; }
}
SHIM(mc_Pause) { ds_halt(G); RET(0, 1); }
SHIM(mc_Stop) { ds_halt(G); RET(0, 1); }
SHIM(mc_GetState) { if (ARG(2)) M32(ARG(2)) = G->running ? 2 : 0; RET(0, 3); }
static const ShimFn k_mc_fns[] = {
    shim_ds_QueryInterface, shim_ds_AddRef, shim_ds_Release, DISPATCH,
    shim_mc_Run, shim_mc_Pause, shim_mc_Stop, shim_mc_GetState, shim_ds_ok1 /* RenderFile */,
    shim_ds_ni2 /* AddSourceFilter */, shim_ds_zero1 /* get_FilterCollection */,
    shim_ds_zero1 /* get_RegFilterCollection */, shim_mc_Stop /* StopWhenReady */,
};

/* IMediaPosition: REFTIME is a double in seconds */
static void put_d(uint32_t a, double v) { if (a) memcpy(MEM + a, &v, 8); }
static double arg_d(CPU *c, int n) {
    double v;
    memcpy(&v, MEM + c->r[4] + 4 + 4 * n, 8);
    return v;
}
SHIM(mp_get_Duration) { put_d(ARG(1), DS_TRACK_SECONDS); RET(0, 2); }
SHIM(mp_put_CurrentPosition) {
    Graph *g = G;
    double p = arg_d(c, 1);
    g->pos = p < 0 ? 0 : p;
    g->run_ns = ds_now_ns();
    if (g->pos < DS_TRACK_SECONDS) g->completed = 0;
    RET(0, 3);
}
SHIM(mp_get_CurrentPosition) { put_d(ARG(1), g_pos(G)); RET(0, 2); }
SHIM(mp_get_StopTime) { put_d(ARG(1), DS_TRACK_SECONDS); RET(0, 2); }
SHIM(mp_get_Rate) { put_d(ARG(1), 1.0); RET(0, 2); }
SHIM(mp_put_d) { RET(0, 3); }
SHIM(mp_get_zero) { put_d(ARG(1), 0.0); RET(0, 2); }
SHIM(mp_can) { if (ARG(1)) M32(ARG(1)) = 0xFFFFFFFFu; RET(0, 2); }
static const ShimFn k_mp_fns[] = {
    shim_ds_QueryInterface, shim_ds_AddRef, shim_ds_Release, DISPATCH,
    shim_mp_get_Duration, shim_mp_put_CurrentPosition, shim_mp_get_CurrentPosition, shim_mp_get_StopTime,
    shim_mp_put_d /* put_StopTime */, shim_mp_get_zero /* get_PrerollTime */, shim_mp_put_d /* put_PrerollTime */,
    shim_mp_put_d /* put_Rate */, shim_mp_get_Rate, shim_mp_can /* CanSeekForward */, shim_mp_can /* CanSeekBackward */,
};

/* IBasicAudio */
SHIM(ba_put_Volume) { G->volume = (int32_t)ARG(1); RET(0, 2); }
SHIM(ba_get_Volume) { if (ARG(1)) M32(ARG(1)) = (uint32_t)G->volume; RET(0, 2); }
static const ShimFn k_ba_fns[] = {
    shim_ds_QueryInterface, shim_ds_AddRef, shim_ds_Release, DISPATCH,
    shim_ba_put_Volume, shim_ba_get_Volume, shim_ds_ok1 /* put_Balance */, shim_ds_zero1 /* get_Balance */,
};

/* IMediaEvent(Ex) */
SHIM(me_GetEvent) {
    Graph *g = G;
    if (!g->completed && g_pos(g) >= DS_TRACK_SECONDS) {
        g->completed = 1;
        if (ARG(1)) M32(ARG(1)) = 1; /* EC_COMPLETE */
        if (ARG(2)) M32(ARG(2)) = 0;
        if (ARG(3)) M32(ARG(3)) = 0;
        RET(0, 5);
    }
    RET(E_ABORT_, 5); /* this + 4 arguments (code, param1, param2, timeout) */
}
SHIM(me_WaitForCompletion) {
    if (ARG(2)) M32(ARG(2)) = 0;
    RET(E_ABORT_, 3);
}
static const ShimFn k_me_fns[] = {
    shim_ds_QueryInterface, shim_ds_AddRef, shim_ds_Release, DISPATCH,
    shim_ds_zero1 /* GetEventHandle */, shim_me_GetEvent, shim_me_WaitForCompletion,
    shim_ds_ok1 /* CancelDefaultHandling */, shim_ds_ok1 /* RestoreDefaultHandling */,
    shim_ds_ok3 /* FreeEventParams */, shim_ds_ok3 /* SetNotifyWindow */, shim_ds_ok1 /* SetNotifyFlags */,
    shim_ds_zero1 /* GetNotifyFlags */,
};

/* Called by CoCreateInstance(clsid, outer, ctx, iid, out). */
int dshow_create(uint32_t clsid, uint32_t iid, uint32_t *out) {
    if (!guid_eq(clsid, CLSID_FilterGraph)) return 0;
    static int done;
    if (!done) {
        done = 1;
        hcom_class_init(&k_gb, "IGraphBuilder", k_gb_fns, sizeof k_gb_fns / sizeof k_gb_fns[0]);
        hcom_class_init(&k_mc, "IMediaControl", k_mc_fns, sizeof k_mc_fns / sizeof k_mc_fns[0]);
        hcom_class_init(&k_mp, "IMediaPosition", k_mp_fns, sizeof k_mp_fns / sizeof k_mp_fns[0]);
        hcom_class_init(&k_ba, "IBasicAudio", k_ba_fns, sizeof k_ba_fns / sizeof k_ba_fns[0]);
        hcom_class_init(&k_me, "IMediaEvent", k_me_fns, sizeof k_me_fns / sizeof k_me_fns[0]);
    }
    Graph *g = calloc(1, sizeof *g);
    *out = ds_query(g, iid);
    if (!*out) { free(g); return 0; }
    return 1;
}
