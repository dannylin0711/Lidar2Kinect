/* The replacement OpenNI.dll: contexts, the depth / image / user nodes, and NITE's skeleton, on the L2K1 receiver.
 * What the game calls and why each answer is what it is: docs/reference/games/danz-base.md section 3.
 * One lock covers every call, callbacks included. Handles are never freed: the game's finalizers may still use them. */
#include "l2kw_base.h"
#include "xn_hub.h"

#include <stdio.h>
#include <string.h>
#include <vector>

using l2kw::log;
using l2kw::now_us;

namespace {

const XnVersion kVersion = {1, 5, 7, 8}; /* the game's own OpenNI.dll */
const uint32_t kFps = 30;
const char kPose[] = "Psi";

struct Lock {
    CRITICAL_SECTION cs;
    Lock() { InitializeCriticalSection(&cs); }
} g_lock;

struct Guard {
    Guard() { EnterCriticalSection(&g_lock.cs); }
    ~Guard() { LeaveCriticalSection(&g_lock.cs); }
};

struct Context;
struct Node;

struct NodeInfo {
    XnProductionNodeDescription desc;
    char instance[32];
    Node *node; /* NULL: a node that could be created */
};

struct Node {
    Context *ctx;
    int type, refs; /* refs 0 = destroyed */
    bool generating, is_new;
    NodeInfo info;
};

/* One skeleton slot as an OpenNI user; user id = slot + 1. */
struct User {
    bool exists;
    bool live; /* tracked in the newest frame (else the joints below are its last ones) */
    bool calibrating, calibrated, tracking;
    bool calibration_started; /* the start callback was sent */
    uint32_t tracking_id;
    l2k_skeleton skel;
};

struct Context {
    int refs;
    bool dead, mirror;
    std::vector<Node *> nodes;
    User users[L2K_SKELETON_SLOTS];
};

enum CallbackKind { CB_NEVER, CB_SHUTDOWN, CB_USER, CB_CALIBRATION, CB_CALIBRATION_COMPLETE };
struct Callback {
    const void *owner;
    CallbackKind kind;
    void *fn, *fn2;
    void *cookie;
};

struct ListItem {
    NodeInfo *info;
    ListItem *prev, *next;
};
struct NodeList {
    ListItem *first, *last;
};

std::vector<Callback *> g_callbacks;
xn::Frame g_frame;
XnLabel g_one_user[xn::MAP_PIXELS]; /* xnGetUserPixels for a single user */

struct Stats {
    unsigned updates, frames;
    uint64_t busy_us, worst_us, since;
} g_stats;

/* ---- callbacks ---- */

bool registered(const Callback *cb) {
    for (const Callback *c : g_callbacks)
        if (c == cb) return true;
    return false;
}

/* Calls `call` for every callback of the kind; a callback may register or unregister others. */
template <typename F> void fire(const void *owner, CallbackKind kind, F call) {
    std::vector<Callback *> now = g_callbacks;
    for (Callback *cb : now)
        if (cb->owner == owner && cb->kind == kind && registered(cb)) call(*cb);
}

XnStatus add_callback(const void *owner, CallbackKind kind, void *fn, void *fn2, void *cookie, void **out) {
    if (!owner) return XN_STATUS_NULL_INPUT_PTR;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    Callback *cb = new Callback{owner, kind, fn, fn2, cookie};
    g_callbacks.push_back(cb);
    *out = cb;
    return XN_STATUS_OK;
}

void remove_callbacks_of(const void *owner) {
    for (size_t i = g_callbacks.size(); i-- > 0;)
        if (g_callbacks[i]->owner == owner) g_callbacks.erase(g_callbacks.begin() + i);
}

/* ---- nodes ---- */

const char *type_name(int type) {
    static const char *const names[] = {"Unknown",  "Device",  "Depth", "Image", "Audio", "IR",             "User",      "Recorder",    "Player",
                                        "Gesture", "Scene",   "Hands", "Codec", "ProductionNode", "Generator", "MapGenerator", "Script"};
    return type >= 0 && type <= XN_NODE_TYPE_SCRIPT ? names[type] : names[0];
}

bool can_create(int type) { return type == XN_NODE_TYPE_DEPTH || type == XN_NODE_TYPE_IMAGE || type == XN_NODE_TYPE_USER; }

void fill_info(NodeInfo &info, int type, Node *node) {
    memset(&info, 0, sizeof info);
    info.desc.type = type;
    strcpy_s(info.desc.vendor, "Lidar2Kinect");
    strcpy_s(info.desc.name, type_name(type));
    info.desc.version = kVersion;
    if (node) sprintf_s(info.instance, "%s1", type_name(type));
    info.node = node;
}

Node *find_node(Context *ctx, int type) {
    for (Node *n : ctx->nodes)
        if (n->type == type && n->refs > 0) return n;
    return nullptr;
}

/* Asks the app for what the running nodes of every context need. */
std::vector<Context *> g_contexts;
void update_wanted() {
    uint32_t want = 0;
    for (Context *c : g_contexts) {
        if (c->dead) continue;
        for (Node *n : c->nodes) {
            if (n->refs <= 0 || !n->generating) continue;
            want |= L2K_STREAM_SKELETON;
            want |= n->type == XN_NODE_TYPE_IMAGE ? L2K_STREAM_COLOR : L2K_STREAM_DEPTH;
        }
    }
    xn::hub_want(want);
}

XnStatus create_node(Context *ctx, int type, void **out) {
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    *out = nullptr;
    if (!can_create(type)) {
        log("game: create %s node -> none present", type_name(type));
        return XN_STATUS_NO_NODE_PRESENT;
    }
    Node *n = find_node(ctx, type);
    if (n) {
        n->refs++;
    } else {
        n = new Node();
        n->ctx = ctx;
        n->type = type;
        n->refs = 1;
        fill_info(n->info, type, n);
        ctx->nodes.push_back(n);
        if (type == XN_NODE_TYPE_USER) memset(ctx->users, 0, sizeof ctx->users);
        log("game: %s node created", type_name(type));
    }
    *out = n;
    return XN_STATUS_OK;
}

void release_node(Node *n) {
    if (!n || n->refs <= 0 || --n->refs > 0) return;
    n->generating = false;
    remove_callbacks_of(n);
    update_wanted();
    log("game: %s node released", type_name(n->type));
}

void shut_down(Context *ctx) {
    if (ctx->dead) return;
    ctx->dead = true;
    log("game: context shut down");
    fire(ctx, CB_SHUTDOWN, [&](Callback &cb) { ((XnContextShuttingDown)cb.fn)(ctx, cb.cookie); });
    remove_callbacks_of(ctx);
    for (Node *n : ctx->nodes) {
        n->refs = 0;
        n->generating = false;
        remove_callbacks_of(n);
    }
    update_wanted();
}

/* ---- users ---- */

User *find_user(Node *n, XnUserID id) {
    if (!n || n->type != XN_NODE_TYPE_USER || id < 1 || id > L2K_SKELETON_SLOTS) return nullptr;
    User &u = n->ctx->users[id - 1];
    return u.exists ? &u : nullptr;
}

void update_users(Node *n) {
    User *users = n->ctx->users;
    for (int i = 0; i < L2K_SKELETON_SLOTS; i++) {
        const l2k_skeleton &s = g_frame.skel.skeletons[i];
        User &u = users[i];
        XnUserID id = (XnUserID)(i + 1);
        if (u.exists && (s.state == L2K_SKELETON_NOT_TRACKED || s.tracking_id != u.tracking_id)) {
            log("game: user %u lost%s", id, u.tracking ? " (was tracked)" : "");
            memset(&u, 0, sizeof u);
            fire(n, CB_USER, [&](Callback &cb) {
                if (cb.fn2) ((XnUserHandler)cb.fn2)(n, id, cb.cookie);
            });
        }
        if (!u.exists && s.state == L2K_SKELETON_TRACKED) {
            u.exists = u.live = true;
            u.tracking_id = s.tracking_id;
            u.skel = s;
            log("game: new user %u at (%.2f, %.2f, %.2f) m", id, s.position.x, s.position.y, s.position.z);
            fire(n, CB_USER, [&](Callback &cb) {
                if (cb.fn) ((XnUserHandler)cb.fn)(n, id, cb.cookie);
            });
        } else if (u.exists) {
            u.live = s.state == L2K_SKELETON_TRACKED;
            if (u.live) u.skel = s;
        }
    }
}

/* A body the app tracks needs no calibration: every request succeeds at the next update that sees it. */
void finish_calibrations(Node *n) {
    for (int i = 0; i < L2K_SKELETON_SLOTS; i++) {
        User &u = n->ctx->users[i];
        XnUserID id = (XnUserID)(i + 1);
        if (!u.exists || !u.calibrating) continue;
        if (!u.calibration_started) {
            u.calibration_started = true;
            fire(n, CB_CALIBRATION, [&](Callback &cb) {
                if (cb.fn) ((XnUserHandler)cb.fn)(n, id, cb.cookie);
            });
        }
        if (!u.calibrating || !u.live) continue;
        u.calibrating = u.calibration_started = false;
        u.calibrated = true;
        fire(n, CB_CALIBRATION, [&](Callback &cb) {
            if (cb.fn2) ((XnCalibrationEnd)cb.fn2)(n, id, TRUE, cb.cookie);
        });
        fire(n, CB_CALIBRATION_COMPLETE,
             [&](Callback &cb) { ((XnCalibrationComplete)cb.fn)(n, id, XN_CALIBRATION_STATUS_OK, cb.cookie); });
    }
}

void report(uint64_t started, bool new_frame) {
    uint64_t now = now_us(), busy = now - started;
    g_stats.updates++;
    g_stats.frames += new_frame;
    g_stats.busy_us += busy;
    if (busy > g_stats.worst_us) g_stats.worst_us = busy;
    if (!g_stats.since) g_stats.since = now;
    if (now - g_stats.since < 5000000) return;
    double s = (now - g_stats.since) / 1e6;
    int users = 0, tracked = 0;
    for (Context *c : g_contexts)
        for (const User &u : c->users) users += u.exists, tracked += u.tracking;
    log("game: last %.0f s: updates %.1f/s, new skeletons %.1f/s, update %.2f ms (worst %.2f), users %d, tracked %d, sender %s", s,
        g_stats.updates / s, g_stats.frames / s, g_stats.busy_us / 1000.0 / g_stats.updates, g_stats.worst_us / 1000.0, users, tracked,
        g_frame.present ? "present" : "absent");
    memset(&g_stats, 0, sizeof g_stats);
    g_stats.since = now;
}

XnStatus update(Context *ctx) {
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    uint64_t started = now_us();
    uint32_t skel = g_frame.skel_serial, depth = g_frame.depth_serial, color = g_frame.color_serial;
    xn::hub_latch(g_frame);
    for (Node *n : ctx->nodes)
        n->is_new = n->type == XN_NODE_TYPE_IMAGE   ? g_frame.color_serial != color
                    : n->type == XN_NODE_TYPE_DEPTH ? g_frame.depth_serial != depth
                                                    : g_frame.skel_serial != skel;
    Node *user = find_node(ctx, XN_NODE_TYPE_USER);
    if (user && user->generating) {
        if (g_frame.skel_serial != skel) update_users(user);
        finish_calibrations(user);
    }
    report(started, g_frame.skel_serial != skel);
    return XN_STATUS_OK;
}

XnStatus wait_and_update(Context *ctx) {
    uint32_t serial;
    {
        Guard g;
        serial = g_frame.skel_serial;
    }
    xn::hub_wait(serial, 1000 / kFps); /* a sensor that sees nobody still delivers frames */
    Guard g;
    return update(ctx);
}

/* ---- data ---- */

const void *node_data(const Node *n) {
    if (!n) return nullptr;
    switch (n->type) {
    case XN_NODE_TYPE_IMAGE: return g_frame.rgb;
    case XN_NODE_TYPE_DEPTH: return g_frame.depth;
    default: return g_frame.labels;
    }
}
uint32_t bytes_per_pixel(const Node *n) { return n && n->type == XN_NODE_TYPE_IMAGE ? 3 : 2; }
uint32_t frame_id(const Node *n) {
    if (!n) return 0;
    return n->type == XN_NODE_TYPE_IMAGE ? g_frame.color_serial : n->type == XN_NODE_TYPE_DEPTH ? g_frame.depth_serial : g_frame.skel_serial;
}
uint64_t timestamp(const Node *n) {
    if (!n) return 0;
    return n->type == XN_NODE_TYPE_IMAGE ? g_frame.color_us : n->type == XN_NODE_TYPE_DEPTH ? g_frame.depth_us : g_frame.skel_us;
}

void fill_map(XnMapMetaData *map, const Node *n) {
    if (!map) return;
    map->res[0] = map->full_res[0] = xn::MAP_W;
    map->res[1] = map->full_res[1] = xn::MAP_H;
    map->offset[0] = map->offset[1] = 0;
    map->pixel_format = n->type == XN_NODE_TYPE_IMAGE ? XN_PIXEL_FORMAT_RGB24 : XN_PIXEL_FORMAT_GRAYSCALE_16_BIT;
    map->fps = kFps;
    if (XnOutputMetaData *out = map->output) {
        out->timestamp = timestamp(n);
        out->frame_id = frame_id(n);
        out->data_size = xn::MAP_PIXELS * bytes_per_pixel(n);
        out->is_new = n->is_new;
    }
}

const struct {
    XnStatus status;
    const char *name;
} kStatusNames[] = {
    {XN_STATUS_OK, "XN_STATUS_OK"},
    {XN_STATUS_ERROR, "XN_STATUS_ERROR"},
    {XN_STATUS_NULL_INPUT_PTR, "XN_STATUS_NULL_INPUT_PTR"},
    {XN_STATUS_NULL_OUTPUT_PTR, "XN_STATUS_NULL_OUTPUT_PTR"},
    {XN_STATUS_OUTPUT_BUFFER_OVERFLOW, "XN_STATUS_OUTPUT_BUFFER_OVERFLOW"},
    {XN_STATUS_NO_MATCH, "XN_STATUS_NO_MATCH"},
    {XN_STATUS_NOT_IMPLEMENTED, "XN_STATUS_NOT_IMPLEMENTED"},
    {XN_STATUS_BAD_PARAM, "XN_STATUS_BAD_PARAM"},
    {XN_STATUS_NO_NODE_PRESENT, "XN_STATUS_NO_NODE_PRESENT"},
    {XN_STATUS_NO_SUCH_PROPERTY, "XN_STATUS_NO_SUCH_PROPERTY"},
    {XN_STATUS_NO_SUCH_USER, "XN_STATUS_NO_SUCH_USER"},
    {XN_STATUS_USER_IS_NOT_BEING_TRACKED, "XN_STATUS_USER_IS_NOT_BEING_TRACKED"},
    {XN_STATUS_JOINT_IS_NOT_ACTIVE, "XN_STATUS_JOINT_IS_NOT_ACTIVE"},
};

NodeList *new_list() { return new NodeList(); }
void list_add(NodeList *l, NodeInfo *info) {
    ListItem *it = new ListItem{info, l->last, nullptr};
    (l->last ? l->last->next : l->first) = it;
    l->last = it;
}

NodeInfo *creatable_info(int type) {
    static NodeInfo infos[XN_NODE_TYPE_SCRIPT + 1];
    if (!infos[type].desc.type) fill_info(infos[type], type, nullptr);
    return &infos[type];
}

Node *N(void *h) { return (Node *)h; }
Context *C(void *h) { return (Context *)h; }

} // namespace

/* Exported by name through openni.def, which also points every other name at a stub below. */
#define XNAPI extern "C"

/* ---- stubs ---- */
XNAPI XnStatus l2k_not_implemented() {
    static bool said;
    if (!said) log("game: a function this DLL does not provide was called (further ones are not logged)");
    said = true;
    return XN_STATUS_NOT_IMPLEMENTED;
}
XNAPI uint64_t l2k_zero() { return 0; } /* FALSE, NULL, 0, or nothing for a void function */
XNAPI double l2k_zero_real() { return 0; }
XNAPI XnStatus l2k_ok() { return XN_STATUS_OK; }
/* xnRegisterTo...(handle, handler, cookie, out) for events that never happen here. */
XNAPI XnStatus l2k_register_never(void *h, void *fn, void *cookie, void **out) {
    Guard g;
    return add_callback(h, CB_NEVER, fn, nullptr, cookie, out);
}
/* Every xnUnregister...(handle, callback). */
XNAPI void l2k_unregister(void *, void *callback) {
    Guard g;
    for (size_t i = 0; i < g_callbacks.size(); i++) {
        if (g_callbacks[i] != callback) continue;
        g_callbacks.erase(g_callbacks.begin() + i);
        return;
    }
}

/* ---- context ---- */
XNAPI XnStatus xnGetVersion(XnVersion *v) {
    if (!v) return XN_STATUS_NULL_OUTPUT_PTR;
    *v = kVersion;
    return XN_STATUS_OK;
}
XNAPI int xnVersionCompare(const XnVersion *a, const XnVersion *b) {
    if (a->major != b->major) return a->major < b->major ? -1 : 1;
    if (a->minor != b->minor) return a->minor < b->minor ? -1 : 1;
    if (a->maintenance != b->maintenance) return a->maintenance < b->maintenance ? -1 : 1;
    if (a->build != b->build) return a->build < b->build ? -1 : 1;
    return 0;
}
XNAPI XnStatus xnInit(void **out) {
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    xn::hub_start();
    Guard g;
    Context *c = new Context();
    c->refs = 1;
    c->mirror = true;
    g_contexts.push_back(c);
    log("game: xnInit (OpenNI %u.%u.%u.%u)", kVersion.major, kVersion.minor, kVersion.maintenance, kVersion.build);
    *out = c;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnContextAddRef(void *ctx) {
    Guard g;
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    C(ctx)->refs++;
    return XN_STATUS_OK;
}
XNAPI void xnContextRelease(void *ctx) {
    Guard g;
    if (ctx && C(ctx)->refs > 0 && --C(ctx)->refs == 0) shut_down(C(ctx));
}
XNAPI void xnForceShutdown(void *ctx) {
    Guard g;
    if (ctx) shut_down(C(ctx));
}
XNAPI void xnShutdown(void *ctx) { xnContextRelease(ctx); }
XNAPI XnStatus xnContextRegisterForShutdown(void *ctx, XnContextShuttingDown fn, void *cookie, void **out) {
    Guard g;
    return add_callback(ctx, CB_SHUTDOWN, (void *)fn, nullptr, cookie, out);
}
XNAPI XnStatus xnGetGlobalErrorState(void *) { return XN_STATUS_OK; }
XNAPI XnStatus xnGetNodeErrorState(void *) { return XN_STATUS_OK; }
XNAPI XnStatus xnSetGlobalMirror(void *ctx, XnBool mirror) {
    Guard g;
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    C(ctx)->mirror = mirror != 0;
    log("game: mirror %s%s", mirror ? "on" : "off", mirror ? "" : " (not provided: the image stays mirrored)");
    return XN_STATUS_OK;
}
XNAPI XnBool xnGetGlobalMirror(void *ctx) { return ctx && C(ctx)->mirror; }
XNAPI XnStatus xnSetMirror(void *node, XnBool mirror) { return node ? xnSetGlobalMirror(N(node)->ctx, mirror) : (XnStatus)XN_STATUS_NULL_INPUT_PTR; }
XNAPI XnBool xnIsMirrored(void *node) { return node && N(node)->ctx->mirror; }

static XnStatus set_generating(Node *n, bool on) {
    if (!n) return XN_STATUS_NULL_INPUT_PTR;
    if (n->generating != on) log("game: %s node %s", type_name(n->type), on ? "started" : "stopped");
    n->generating = on;
    update_wanted();
    return XN_STATUS_OK;
}
static XnStatus set_generating_all(Context *ctx, bool on) {
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    for (Node *n : ctx->nodes)
        if (n->refs > 0) set_generating(n, on);
    return XN_STATUS_OK;
}
XNAPI XnStatus xnStartGeneratingAll(void *ctx) {
    Guard g;
    return set_generating_all(C(ctx), true);
}
XNAPI XnStatus xnStopGeneratingAll(void *ctx) {
    Guard g;
    return set_generating_all(C(ctx), false);
}
XNAPI XnStatus xnStartGenerating(void *node) {
    Guard g;
    return set_generating(N(node), true);
}
XNAPI XnStatus xnStopGenerating(void *node) {
    Guard g;
    return set_generating(N(node), false);
}
XNAPI XnBool xnIsGenerating(void *node) {
    Guard g;
    return node && N(node)->generating;
}

XNAPI XnStatus xnWaitNoneUpdateAll(void *ctx) {
    Guard g;
    return update(C(ctx));
}
XNAPI XnStatus xnWaitAndUpdateAll(void *ctx) { return wait_and_update(C(ctx)); }
XNAPI XnStatus xnWaitAnyUpdateAll(void *ctx) { return wait_and_update(C(ctx)); }
XNAPI XnStatus xnWaitOneUpdateAll(void *ctx, void *) { return wait_and_update(C(ctx)); }
XNAPI XnStatus xnWaitAndUpdateData(void *node) { return node ? wait_and_update(N(node)->ctx) : (XnStatus)XN_STATUS_NULL_INPUT_PTR; }

/* ---- creating and finding nodes ---- */
XNAPI XnStatus xnCreateAnyProductionTree(void *ctx, int type, void *, void **out, void *) {
    Guard g;
    return create_node(C(ctx), type, out);
}
XNAPI XnStatus xnCreateProductionTree(void *ctx, NodeInfo *info, void **out) {
    Guard g;
    return info ? create_node(C(ctx), info->desc.type, out) : (XnStatus)XN_STATUS_NULL_INPUT_PTR;
}
XNAPI XnStatus xnCreateDepthGenerator(void *ctx, void **out, void *, void *) {
    Guard g;
    return create_node(C(ctx), XN_NODE_TYPE_DEPTH, out);
}
XNAPI XnStatus xnCreateImageGenerator(void *ctx, void **out, void *, void *) {
    Guard g;
    return create_node(C(ctx), XN_NODE_TYPE_IMAGE, out);
}
XNAPI XnStatus xnCreateUserGenerator(void *ctx, void **out, void *, void *) {
    Guard g;
    return create_node(C(ctx), XN_NODE_TYPE_USER, out);
}
static XnStatus find_existing(void *ctx, int type, void **out, bool add_ref) {
    Guard g;
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    Node *n = find_node(C(ctx), type);
    *out = n;
    if (n && add_ref) n->refs++;
    return n ? XN_STATUS_OK : XN_STATUS_NO_MATCH;
}
XNAPI XnStatus xnFindExistingNodeByType(void *ctx, int type, void **out) { return find_existing(ctx, type, out, false); }
XNAPI XnStatus xnFindExistingRefNodeByType(void *ctx, int type, void **out) { return find_existing(ctx, type, out, true); }

XNAPI XnStatus xnProductionNodeAddRef(void *node) {
    Guard g;
    if (!node) return XN_STATUS_NULL_INPUT_PTR;
    N(node)->refs++;
    return XN_STATUS_OK;
}
XNAPI void xnProductionNodeRelease(void *node) {
    Guard g;
    release_node(N(node));
}
XNAPI void *xnGetContextFromNodeHandle(void *node) { return node ? N(node)->ctx : nullptr; }
XNAPI void *xnGetRefContextFromNodeHandle(void *node) {
    Guard g;
    if (!node) return nullptr;
    N(node)->ctx->refs++;
    return N(node)->ctx;
}
XNAPI const char *xnGetNodeName(void *node) { return node ? N(node)->info.instance : nullptr; }
XNAPI NodeInfo *xnGetNodeInfo(void *node) { return node ? &N(node)->info : nullptr; }

XNAPI const char *xnProductionNodeTypeToString(int type) { return type_name(type); }
XNAPI XnBool xnIsTypeGenerator(int type) {
    return (type >= XN_NODE_TYPE_DEPTH && type <= XN_NODE_TYPE_USER) || (type >= XN_NODE_TYPE_GESTURE && type <= XN_NODE_TYPE_HANDS) ||
           type == XN_NODE_TYPE_GENERATOR || type == XN_NODE_TYPE_MAP_GENERATOR;
}
XNAPI XnBool xnIsTypeDerivedFrom(int type, int base) {
    if (type < 1 || type > XN_NODE_TYPE_SCRIPT) return FALSE;
    if (type == base || base == XN_NODE_TYPE_PRODUCTION_NODE) return TRUE;
    if (base == XN_NODE_TYPE_GENERATOR) return xnIsTypeGenerator(type);
    if (base == XN_NODE_TYPE_MAP_GENERATOR)
        return type == XN_NODE_TYPE_DEPTH || type == XN_NODE_TYPE_IMAGE || type == XN_NODE_TYPE_IR || type == XN_NODE_TYPE_SCENE;
    return FALSE;
}

/* ---- queries, node lists, errors: enough to walk; nothing is filtered ---- */
XNAPI XnStatus xnNodeQueryAllocate(void **out) {
    static int any_query;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    *out = &any_query;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnEnumerationErrorsAllocate(void **out) {
    static int no_errors;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    *out = &no_errors;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnEnumerationErrorsToString(void *, char *buffer, uint32_t size) {
    if (buffer && size) buffer[0] = 0;
    return XN_STATUS_OK;
}

XNAPI XnStatus xnNodeInfoListAllocate(void **out) {
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    *out = new_list();
    return XN_STATUS_OK;
}
XNAPI void xnNodeInfoListFree(NodeList *list) {
    if (!list) return;
    for (ListItem *it = list->first; it;) {
        ListItem *next = it->next;
        delete it;
        it = next;
    }
    delete list;
}
XNAPI XnStatus xnEnumerateExistingNodesByType(void *ctx, int type, void **out) {
    Guard g;
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    NodeList *l = new_list();
    for (Node *n : C(ctx)->nodes)
        if (n->refs > 0 && xnIsTypeDerivedFrom(n->type, type)) list_add(l, &n->info);
    *out = l;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnEnumerateExistingNodes(void *ctx, void **out) {
    return xnEnumerateExistingNodesByType(ctx, XN_NODE_TYPE_PRODUCTION_NODE, out);
}
XNAPI XnStatus xnEnumerateProductionTrees(void *ctx, int type, void *, void **out, void *) {
    Guard g;
    if (!ctx) return XN_STATUS_NULL_INPUT_PTR;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    *out = nullptr;
    if (!can_create(type)) return XN_STATUS_NO_NODE_PRESENT;
    NodeList *l = new_list();
    list_add(l, creatable_info(type));
    *out = l;
    return XN_STATUS_OK;
}
/* an iterator is one pointer, passed and returned by value */
XNAPI ListItem *xnNodeInfoListGetFirst(NodeList *l) { return l ? l->first : nullptr; }
XNAPI ListItem *xnNodeInfoListGetLast(NodeList *l) { return l ? l->last : nullptr; }
XNAPI ListItem *xnNodeInfoListGetNext(ListItem *it) { return it ? it->next : nullptr; }
XNAPI ListItem *xnNodeInfoListGetPrevious(ListItem *it) { return it ? it->prev : nullptr; }
XNAPI NodeInfo *xnNodeInfoListGetCurrent(ListItem *it) { return it ? it->info : nullptr; }
XNAPI XnBool xnNodeInfoListIteratorIsValid(ListItem *it) { return it != nullptr; }
XNAPI XnBool xnNodeInfoListIsEmpty(NodeList *l) { return !l || !l->first; }

XNAPI const XnProductionNodeDescription *xnNodeInfoGetDescription(NodeInfo *info) { return info ? &info->desc : nullptr; }
XNAPI const char *xnNodeInfoGetInstanceName(NodeInfo *info) { return info ? info->instance : nullptr; }
XNAPI const char *xnNodeInfoGetCreationInfo(NodeInfo *) { return ""; }
XNAPI NodeList *xnNodeInfoGetNeededNodes(NodeInfo *) {
    static NodeList empty;
    return &empty;
}
XNAPI void *xnNodeInfoGetHandle(NodeInfo *info) { return info && info->node && info->node->refs > 0 ? info->node : nullptr; }
XNAPI void *xnNodeInfoGetRefHandle(NodeInfo *info) {
    Guard g;
    void *n = xnNodeInfoGetHandle(info);
    if (n) N(n)->refs++;
    return n;
}

XNAPI const char *xnGetStatusName(XnStatus status) {
    for (const auto &s : kStatusNames)
        if (s.status == status) return s.name;
    return "Unknown status";
}
XNAPI const char *xnGetStatusString(XnStatus status) { return xnGetStatusName(status); }

/* ---- every node ---- */
XNAPI XnBool xnIsCapabilitySupported(void *node, const char *name) {
    if (!node || !name) return FALSE;
    switch (N(node)->type) {
    case XN_NODE_TYPE_USER: return !strcmp(name, "User::Skeleton") || !strcmp(name, "User::PoseDetection");
    case XN_NODE_TYPE_DEPTH: return !strcmp(name, "AlternativeViewPoint") || !strcmp(name, "Mirror");
    default: return !strcmp(name, "Mirror");
    }
}
XNAPI XnStatus xnSetIntProperty(void *node, const char *name, uint64_t value) {
    if (!node || !name) return XN_STATUS_NULL_INPUT_PTR;
    log("game: property %s = %llu (ignored)", name, value);
    return XN_STATUS_OK;
}
XNAPI XnStatus xnGetIntProperty(void *, const char *, uint64_t *) { return XN_STATUS_NO_SUCH_PROPERTY; }
XNAPI XnStatus xnGetRealProperty(void *, const char *, double *) { return XN_STATUS_NO_SUCH_PROPERTY; }
XNAPI XnStatus xnGetStringProperty(void *, const char *, char *, uint32_t) { return XN_STATUS_NO_SUCH_PROPERTY; }
XNAPI XnStatus xnGetGeneralProperty(void *, const char *, uint32_t, void *) { return XN_STATUS_NO_SUCH_PROPERTY; }

XNAPI XnBool xnIsDataNew(void *node) {
    Guard g;
    return node && N(node)->is_new;
}
XNAPI const void *xnGetData(void *node) { return node_data(N(node)); }
XNAPI uint32_t xnGetDataSize(void *node) { return node ? xn::MAP_PIXELS * bytes_per_pixel(N(node)) : 0; }
XNAPI uint64_t xnGetTimestamp(void *node) { return timestamp(N(node)); }
XNAPI uint32_t xnGetFrameID(void *node) { return frame_id(N(node)); }

/* ---- maps: 320x240 at 30, the only mode ---- */
XNAPI uint32_t xnGetSupportedMapOutputModesCount(void *) { return 1; }
XNAPI XnStatus xnGetMapOutputMode(void *, XnMapOutputMode *mode) {
    if (!mode) return XN_STATUS_NULL_OUTPUT_PTR;
    *mode = {xn::MAP_W, xn::MAP_H, kFps};
    return XN_STATUS_OK;
}
XNAPI XnStatus xnGetSupportedMapOutputModes(void *node, XnMapOutputMode *modes, uint32_t *count) {
    if (!modes || !count) return XN_STATUS_NULL_OUTPUT_PTR;
    if (*count < 1) return XN_STATUS_OUTPUT_BUFFER_OVERFLOW;
    *count = 1;
    return xnGetMapOutputMode(node, modes);
}
XNAPI XnStatus xnSetMapOutputMode(void *node, const XnMapOutputMode *mode) {
    if (!node || !mode) return XN_STATUS_NULL_INPUT_PTR;
    bool ok = mode->x_res == xn::MAP_W && mode->y_res == xn::MAP_H;
    log("game: %s node: mode %ux%u at %u -> %s", type_name(N(node)->type), mode->x_res, mode->y_res, mode->fps, ok ? "ok" : "refused");
    return ok ? XN_STATUS_OK : XN_STATUS_BAD_PARAM;
}
XNAPI uint32_t xnGetBytesPerPixel(void *node) { return bytes_per_pixel(N(node)); }

XNAPI const XnDepthPixel *xnGetDepthMap(void *) { return g_frame.depth; }
XNAPI uint16_t xnGetDeviceMaxDepth(void *) { return L2K_DEPTH_MAX_MM; }
XNAPI void xnGetDepthMetaData(void *node, XnDepthMetaData *md) {
    Guard g;
    if (!node || !md) return;
    fill_map(md->map, N(node));
    md->data = g_frame.depth;
    md->z_res = L2K_DEPTH_MAX_MM;
}
XNAPI XnStatus xnGetDepthFieldOfView(void *, XnFieldOfView *fov) {
    if (!fov) return XN_STATUS_NULL_OUTPUT_PTR;
    *fov = xn::field_of_view();
    return XN_STATUS_OK;
}
XNAPI XnStatus xnConvertProjectiveToRealWorld(void *, uint32_t count, const XnPoint3D *in, XnPoint3D *out) {
    if (!in || !out) return XN_STATUS_NULL_INPUT_PTR;
    for (uint32_t i = 0; i < count; i++) out[i] = xn::projective_to_world(in[i]);
    return XN_STATUS_OK;
}
XNAPI XnStatus xnConvertRealWorldToProjective(void *, uint32_t count, const XnPoint3D *in, XnPoint3D *out) {
    if (!in || !out) return XN_STATUS_NULL_INPUT_PTR;
    for (uint32_t i = 0; i < count; i++) out[i] = xn::world_to_projective(in[i]);
    return XN_STATUS_OK;
}
/* the app's depth and colour images always share one view */
XNAPI XnBool xnIsViewPointSupported(void *node, void *other) {
    return node && other && N(node)->type == XN_NODE_TYPE_DEPTH && N(other)->type == XN_NODE_TYPE_IMAGE;
}
XNAPI XnStatus xnSetViewPoint(void *node, void *other) { return xnIsViewPointSupported(node, other) ? XN_STATUS_OK : XN_STATUS_BAD_PARAM; }
XNAPI XnBool xnIsViewPointAs(void *node, void *other) { return xnIsViewPointSupported(node, other); }

XNAPI const uint8_t *xnGetImageMap(void *) { return g_frame.rgb; }
XNAPI const uint8_t *xnGetRGB24ImageMap(void *) { return g_frame.rgb; }
XNAPI int xnGetPixelFormat(void *) { return XN_PIXEL_FORMAT_RGB24; }
XNAPI XnBool xnIsPixelFormatSupported(void *, int format) { return format == XN_PIXEL_FORMAT_RGB24; }
XNAPI XnStatus xnSetPixelFormat(void *, int format) { return format == XN_PIXEL_FORMAT_RGB24 ? XN_STATUS_OK : XN_STATUS_BAD_PARAM; }
XNAPI void xnGetImageMetaData(void *node, XnImageMetaData *md) {
    Guard g;
    if (!node || !md) return;
    fill_map(md->map, N(node));
    md->data = g_frame.rgb;
}

/* ---- users ---- */
XNAPI XnStatus xnRegisterUserCallbacks(void *node, XnUserHandler on_new, XnUserHandler on_lost, void *cookie, void **out) {
    Guard g;
    return add_callback(node, CB_USER, (void *)on_new, (void *)on_lost, cookie, out);
}
XNAPI uint16_t xnGetNumberOfUsers(void *node) {
    Guard g;
    uint16_t n = 0;
    for (XnUserID id = 1; id <= L2K_SKELETON_SLOTS; id++) n += find_user(N(node), id) != nullptr;
    return n;
}
XNAPI XnStatus xnGetUsers(void *node, XnUserID *users, uint16_t *count) {
    Guard g;
    if (!users || !count) return XN_STATUS_NULL_OUTPUT_PTR;
    uint16_t n = 0;
    for (XnUserID id = 1; id <= L2K_SKELETON_SLOTS && n < *count; id++)
        if (find_user(N(node), id)) users[n++] = id;
    *count = n;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnGetUserCoM(void *node, XnUserID id, XnPoint3D *com) {
    Guard g;
    if (!com) return XN_STATUS_NULL_OUTPUT_PTR;
    User *u = find_user(N(node), id);
    *com = u ? xn::map_com(u->skel) : XnPoint3D{0, 0, 0};
    return u ? XN_STATUS_OK : XN_STATUS_NO_SUCH_USER;
}
XNAPI XnStatus xnGetUserPixels(void *node, XnUserID id, XnImageMetaData *md) {
    Guard g;
    if (!node) return XN_STATUS_NULL_INPUT_PTR;
    if (!md) return XN_STATUS_NULL_OUTPUT_PTR;
    fill_map(md->map, N(node));
    md->data = g_frame.labels;
    if (id) {
        for (int i = 0; i < xn::MAP_PIXELS; i++) g_one_user[i] = g_frame.labels[i] == id ? (XnLabel)id : 0;
        md->data = g_one_user;
    }
    return XN_STATUS_OK;
}

/* ---- skeleton ---- */
XNAPI XnBool xnIsJointAvailable(void *, int joint) { return xn::joint_available(joint); }
XNAPI XnBool xnIsJointActive(void *, int joint) { return xn::joint_available(joint); }
XNAPI XnBool xnIsProfileAvailable(void *, int profile) { return profile >= 1 && profile <= 5; }
XNAPI XnStatus xnSetSkeletonProfile(void *, int profile) {
    log("game: skeleton profile %d (every joint is provided)", profile);
    return XN_STATUS_OK;
}
XNAPI XnStatus xnSetSkeletonSmoothing(void *, float factor) {
    log("game: skeleton smoothing %.2f (ignored)", factor);
    return XN_STATUS_OK;
}

XNAPI XnStatus xnGetSkeletonJointPosition(void *node, XnUserID id, int joint, XnSkeletonJointPosition *out) {
    Guard g;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    User *u = find_user(N(node), id);
    if (!u) return XN_STATUS_NO_SUCH_USER;
    if (!u->tracking) return XN_STATUS_USER_IS_NOT_BEING_TRACKED;
    if (!xn::map_joint(u->skel, joint, out)) return XN_STATUS_JOINT_IS_NOT_ACTIVE;
    if (!u->live) out->confidence = 0;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnGetSkeletonJointOrientation(void *node, XnUserID id, int joint, XnSkeletonJointOrientation *out) {
    XnSkeletonJointPosition p;
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    XnStatus st = xnGetSkeletonJointPosition(node, id, joint, &p);
    if (st == XN_STATUS_OK) *out = {{1, 0, 0, 0, 1, 0, 0, 0, 1}, 0}; /* not known */
    return st;
}
XNAPI XnStatus xnGetSkeletonJoint(void *node, XnUserID id, int joint, XnSkeletonJointTransformation *out) {
    if (!out) return XN_STATUS_NULL_OUTPUT_PTR;
    XnStatus st = xnGetSkeletonJointOrientation(node, id, joint, &out->orientation);
    return st == XN_STATUS_OK ? xnGetSkeletonJointPosition(node, id, joint, &out->position) : st;
}

XNAPI XnBool xnIsSkeletonTracking(void *node, XnUserID id) {
    Guard g;
    User *u = find_user(N(node), id);
    return u && u->tracking;
}
XNAPI XnBool xnIsSkeletonCalibrated(void *node, XnUserID id) {
    Guard g;
    User *u = find_user(N(node), id);
    return u && u->calibrated;
}
XNAPI XnBool xnIsSkeletonCalibrating(void *node, XnUserID id) {
    Guard g;
    User *u = find_user(N(node), id);
    return u && u->calibrating;
}
XNAPI XnStatus xnRequestSkeletonCalibration(void *node, XnUserID id, XnBool) {
    Guard g;
    User *u = find_user(N(node), id);
    if (!u) return XN_STATUS_NO_SUCH_USER;
    u->calibrating = true;
    u->calibration_started = false;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnStartSkeletonTracking(void *node, XnUserID id) {
    Guard g;
    User *u = find_user(N(node), id);
    if (!u) return XN_STATUS_NO_SUCH_USER;
    if (!u->tracking) log("game: tracking user %u", id);
    u->tracking = true;
    return XN_STATUS_OK;
}
/* These three also succeed for a user who has just left: the game deselects players after losing them. */
XNAPI XnStatus xnAbortSkeletonCalibration(void *node, XnUserID id) {
    Guard g;
    if (User *u = find_user(N(node), id)) u->calibrating = u->calibration_started = false;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnStopSkeletonTracking(void *node, XnUserID id) {
    Guard g;
    User *u = find_user(N(node), id);
    if (u && u->tracking) log("game: no longer tracking user %u", id);
    if (u) u->tracking = false;
    return XN_STATUS_OK;
}
XNAPI XnStatus xnResetSkeleton(void *node, XnUserID id) {
    Guard g;
    if (User *u = find_user(N(node), id)) u->tracking = u->calibrated = u->calibrating = u->calibration_started = false;
    return XN_STATUS_OK;
}
XNAPI XnBool xnNeedPoseForSkeletonCalibration(void *) { return FALSE; }
XNAPI XnStatus xnGetSkeletonCalibrationPose(void *, char *pose) {
    if (!pose) return XN_STATUS_NULL_OUTPUT_PTR;
    strcpy_s(pose, sizeof kPose, kPose);
    return XN_STATUS_OK;
}
XNAPI XnStatus xnRegisterCalibrationCallbacks(void *node, XnUserHandler start, XnCalibrationEnd end, void *cookie, void **out) {
    Guard g;
    return add_callback(node, CB_CALIBRATION, (void *)start, (void *)end, cookie, out);
}
XNAPI XnStatus xnRegisterToCalibrationStart(void *node, XnUserHandler fn, void *cookie, void **out) {
    Guard g;
    return add_callback(node, CB_CALIBRATION, (void *)fn, nullptr, cookie, out);
}
XNAPI XnStatus xnRegisterToCalibrationComplete(void *node, XnCalibrationComplete fn, void *cookie, void **out) {
    Guard g;
    return add_callback(node, CB_CALIBRATION_COMPLETE, (void *)fn, nullptr, cookie, out);
}

/* ---- poses: one is named, none is ever detected (calibration needs none) ---- */
XNAPI uint32_t xnGetNumberOfPoses(void *) { return 1; }
XNAPI XnStatus xnGetAllAvailablePoses(void *, char **poses, uint32_t name_length, uint32_t *count) {
    if (!poses || !count) return XN_STATUS_NULL_OUTPUT_PTR;
    if (*count < 1 || name_length < sizeof kPose) return XN_STATUS_OUTPUT_BUFFER_OVERFLOW;
    strcpy_s(poses[0], name_length, kPose);
    *count = 1;
    return XN_STATUS_OK;
}
XNAPI XnBool xnIsPoseSupported(void *, const char *pose) { return pose && !strcmp(pose, kPose); }
/* Asked for but never answered: xnRegisterToPoseCallbacks(node, start, end, cookie, out). */
XNAPI XnStatus xnRegisterToPoseCallbacks(void *node, void *start, void *end, void *cookie, void **out) {
    Guard g;
    return add_callback(node, CB_NEVER, start, end, cookie, out);
}

XNAPI XnPoint3D xnCreatePoint3D(float x, float y, float z) { return {x, y, z}; }

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        l2kw::init_module(module, L2K_CONSUMER_OPENNI, "OpenNI.dll");
    }
    return TRUE;
}
