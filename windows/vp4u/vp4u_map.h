/* 30-joint body frame -> vp4u bodies: level by `up`, add yaw, place the phone in the game's frame, mirror.
 * docs/reference/games/dancearound.md section 5. Pure functions, tested by tests/test_vp4u.cpp. */
#ifndef VP4U_MAP_H
#define VP4U_MAP_H

#include "vp4u_abi.h"

extern "C" {
#include "l2k/l2k.h"
}

static_assert(L2K_BODY_JOINT_COUNT == VP4U_JOINT_COUNT, "BODY carries vp4u's joint set");
static_assert(L2K_BODY_SPINE_BASE == VP4U_SPINE_BASE && L2K_BODY_NECK == VP4U_NECK && L2K_BODY_FOOT_RIGHT == VP4U_FOOT_RIGHT &&
                  L2K_BODY_SPINE_SHOULDER == VP4U_SPINE_SHOULDER && L2K_BODY_THUMB_RIGHT == VP4U_THUMB_RIGHT &&
                  L2K_BODY_NOSE == VP4U_NOSE && L2K_BODY_EAR_RIGHT == VP4U_EAR_RIGHT,
              "BODY's joint order is vp4u's");

namespace vp4u {

struct MapParams {
    float phone_x;              /* m: the phone's position along the game's x axis (default 0.55, the play area's centre) */
    float phone_z;              /* m: the phone's position along the game's z axis (0 = where the cabinet's cameras were) */
    float phone_height;         /* m above the floor; <= 0 = from the frame's floor plane */
    float default_phone_height; /* used when phone_height <= 0 and the frame has no floor plane */
    float camera_height;        /* m above the floor of the game's coordinate origin (the cabinet's main camera) */
    float yaw_deg;              /* extra rotation about the vertical axis through the phone: +90 moves a point straight
                                 * ahead of the phone to the phone's +x side (the player's right) */
    bool mirror_x;              /* swap the player's left and right (for if docs/reference/games/dancearound.md's open point 1 is wrong) */
};

void map_params_default(MapParams *p);

/* One vp4u body per tracked body of `in` (position-only and empty slots are left out). Returns the number
 * written, at most max_out. `height_used` (optional) receives the phone height the frame was placed with. */
int map_body_frame(const l2k_body_frame &in, const MapParams &p, vp4u_body *out, int max_out, float *height_used = nullptr);

/* The same from a Kinect v1 skeleton frame, through l2k_body_frame_from_skeleton (a sender without BODY). */
int map_frame(const l2k_skeleton_frame &in, const MapParams &p, vp4u_body *out, int max_out, float *height_used = nullptr);

/* Rotation that takes `up` to +y (the shortest one). Applied to a point. Exposed for the tests. */
l2k_vec3 level_point(l2k_vec3 up, l2k_vec3 v);

} // namespace vp4u

#endif /* VP4U_MAP_H */
