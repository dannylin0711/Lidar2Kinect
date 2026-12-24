/* The receiver's side of OpenNI.dll: keeps the newest skeleton, depth and colour for the next update. */
#include "xn_hub.h"
#include "l2kw_base.h"

#include <string.h>

using namespace l2kw;

namespace {

struct Lock {
    CRITICAL_SECTION cs;
    Lock() { InitializeCriticalSection(&cs); }
    void enter() { EnterCriticalSection(&cs); }
    void leave() { LeaveCriticalSection(&cs); }
} g_lock;

struct Guard {
    Guard() { g_lock.enter(); }
    ~Guard() { g_lock.leave(); }
};

/* all under g_lock */
xn::Frame g_in;           /* labels and depth are split when taken, from g_packed */
uint16_t g_packed[xn::MAP_PIXELS];
uint32_t g_caps, g_wanted;
uint64_t g_sender_depth_us; /* when the sender's own depth image last came; 0 = never */
HANDLE g_new_skeleton = CreateEventA(NULL, FALSE, FALSE, NULL);

bool draw_depth(uint64_t now) {
    if (config().depth_source == DEPTH_SENDER) return false;
    if (config().depth_source == DEPTH_SKELETON) return true;
    return !(g_caps & L2K_STREAM_DEPTH) || !g_sender_depth_us || now - g_sender_depth_us > 500000;
}

} // namespace

namespace xn {

void hub_start() { l2kw::start(); }

void hub_want(uint32_t streams) {
    Guard g;
    g_wanted = streams;
}

void hub_latch(Frame &f) {
    Guard g;
    f.present = g_in.present;
    if (f.skel_serial != g_in.skel_serial) {
        f.skel = g_in.skel;
        f.skel_serial = g_in.skel_serial;
        f.skel_us = g_in.skel_us;
    }
    if (f.depth_serial != g_in.depth_serial) {
        split_depth(g_packed, f.labels, f.depth);
        f.depth_serial = g_in.depth_serial;
        f.depth_us = g_in.depth_us;
    }
    if (f.color_serial != g_in.color_serial) {
        memcpy(f.rgb, g_in.rgb, sizeof f.rgb);
        f.color_serial = g_in.color_serial;
        f.color_us = g_in.color_us;
    }
}

bool hub_wait(uint32_t serial, unsigned ms) {
    ULONGLONG end = GetTickCount64() + ms;
    for (;;) {
        {
            Guard g;
            if (g_in.skel_serial != serial) return true;
        }
        ULONGLONG now = GetTickCount64();
        if (now >= end) return false;
        WaitForSingleObject(g_new_skeleton, (DWORD)(end - now));
    }
}

} // namespace xn

/* ---- called by the receiver ---- */
namespace l2kw {

void hub_sender_present(bool present, const SenderInfo &info) {
    {
        Guard g;
        g_in.present = present;
        g_caps = present ? info.caps : 0;
        g_sender_depth_us = 0;
        if (!present) {
            /* the sensor stays; it just sees nobody */
            uint64_t now = now_us();
            memset(&g_in.skel, 0, sizeof g_in.skel);
            memset(g_packed, 0, sizeof g_packed);
            memset(g_in.rgb, 0, sizeof g_in.rgb);
            g_in.skel_serial++, g_in.depth_serial++, g_in.color_serial++;
            g_in.skel_us = g_in.depth_us = g_in.color_us = now;
        }
    }
    SetEvent(g_new_skeleton);
    log("openni: sender \"%s\" %s", info.name, present ? "connected" : "gone");
}

void hub_skeleton(const l2k_skeleton_frame &frame) {
    uint64_t now = now_us();
    {
        Guard g;
        g_in.skel = frame;
        g_in.skel_serial++;
        g_in.skel_us = now;
        if ((g_wanted & L2K_STREAM_DEPTH) && draw_depth(now)) {
            l2k_depth_rasterize(&frame, g_packed, xn::MAP_W, xn::MAP_H, 0);
            g_in.depth_serial++;
            g_in.depth_us = now;
        }
    }
    SetEvent(g_new_skeleton);
}

void hub_depth(const uint16_t *pixels, uint32_t) {
    Guard g;
    g_sender_depth_us = now_us();
    if (config().depth_source == DEPTH_SKELETON) return;
    memcpy(g_packed, pixels, sizeof g_packed);
    g_in.depth_serial++;
    g_in.depth_us = g_sender_depth_us;
}

void hub_color(const uint8_t *bgrx, uint32_t) {
    Guard g;
    xn::shrink_color(bgrx, g_in.rgb);
    g_in.color_serial++;
    g_in.color_us = now_us();
}

uint32_t hub_wanted() {
    Guard g;
    uint32_t w = g_wanted;
    if (config().depth_source == DEPTH_SKELETON) w &= ~(uint32_t)L2K_STREAM_DEPTH;
    return w;
}

/* The game updates at 30 a second out of step with the camera: at 60 it finds a fresher frame. */
uint8_t hub_rate() { return 60; }
uint32_t hub_skeleton_flags() { return 0; }
void hub_body(const l2k_body_frame &) {}
void hub_tick() {}

} // namespace l2kw
