/* Between the L2K1 receiver thread and the OpenNI calls: the newest data of each kind, taken by an update. */
#ifndef XN_HUB_H
#define XN_HUB_H

#include "xn_map.h"

namespace xn {

/* What the game sees until its next update call. A serial counts the frames of its kind. */
struct Frame {
    l2k_skeleton_frame skel;
    XnLabel labels[MAP_PIXELS];
    XnDepthPixel depth[MAP_PIXELS];
    uint8_t rgb[MAP_PIXELS * 3];
    uint32_t skel_serial, depth_serial, color_serial;
    uint64_t skel_us, depth_us, color_us; /* arrival, l2kw::now_us clock */
    bool present;                         /* a sender is connected */
};

/* Starts the receiver (idempotent). */
void hub_start();
/* The streams the game's running nodes need (L2K_STREAM_*). */
void hub_want(uint32_t streams);
/* Copies whatever is newer than `f` holds. */
void hub_latch(Frame &f);
/* Waits up to `ms` for a skeleton frame newer than `serial`. */
bool hub_wait(uint32_t serial, unsigned ms);

} // namespace xn

#endif /* XN_HUB_H */
