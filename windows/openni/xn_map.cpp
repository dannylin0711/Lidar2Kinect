/* Kinect skeleton space and images -> OpenNI. Joint placement: docs/reference/games/danz-base.md section 5. */
#include "xn_map.h"

#include <math.h>

namespace xn {

static int source_joint(int joint) {
    switch (joint) {
    case XN_SKEL_HEAD: return L2K_JOINT_HEAD;
    case XN_SKEL_NECK: return L2K_JOINT_SHOULDER_CENTER;
    case XN_SKEL_LEFT_SHOULDER: return L2K_JOINT_SHOULDER_LEFT;
    case XN_SKEL_LEFT_ELBOW: return L2K_JOINT_ELBOW_LEFT;
    case XN_SKEL_LEFT_HAND: return L2K_JOINT_HAND_LEFT;
    case XN_SKEL_RIGHT_SHOULDER: return L2K_JOINT_SHOULDER_RIGHT;
    case XN_SKEL_RIGHT_ELBOW: return L2K_JOINT_ELBOW_RIGHT;
    case XN_SKEL_RIGHT_HAND: return L2K_JOINT_HAND_RIGHT;
    case XN_SKEL_LEFT_HIP: return L2K_JOINT_HIP_LEFT;
    case XN_SKEL_LEFT_KNEE: return L2K_JOINT_KNEE_LEFT;
    case XN_SKEL_LEFT_FOOT: return L2K_JOINT_FOOT_LEFT;
    case XN_SKEL_RIGHT_HIP: return L2K_JOINT_HIP_RIGHT;
    case XN_SKEL_RIGHT_KNEE: return L2K_JOINT_KNEE_RIGHT;
    case XN_SKEL_RIGHT_FOOT: return L2K_JOINT_FOOT_RIGHT;
    default: return -1;
    }
}

static XnPoint3D to_mm(l2k_vec3 v) { return {v.x * 1000.0f, v.y * 1000.0f, v.z * 1000.0f}; }

bool joint_available(int joint) { return joint == XN_SKEL_TORSO || source_joint(joint) >= 0; }

bool map_joint(const l2k_skeleton &s, int joint, XnSkeletonJointPosition *out) {
    if (joint == XN_SKEL_TORSO) {
        /* halfway between the shoulder line and the hip line: the length the game scales the body by */
        const l2k_vec3 &a = s.joints[L2K_JOINT_SHOULDER_LEFT], &b = s.joints[L2K_JOINT_SHOULDER_RIGHT];
        const l2k_vec3 &c = s.joints[L2K_JOINT_HIP_LEFT], &d = s.joints[L2K_JOINT_HIP_RIGHT];
        l2k_vec3 m = {(a.x + b.x + c.x + d.x) / 4, (a.y + b.y + c.y + d.y) / 4, (a.z + b.z + c.z + d.z) / 4};
        out->position = to_mm(m);
        out->confidence = 1.0f; /* the game drops the whole frame at 0.5 or less */
        return true;
    }
    int j = source_joint(joint);
    if (j < 0) return false;
    out->position = to_mm(s.joints[j]);
    out->confidence = s.joint_state[j] == L2K_JOINT_TRACKED ? 1.0f : s.joint_state[j] == L2K_JOINT_INFERRED ? 0.5f : 0.0f;
    return true;
}

XnPoint3D map_com(const l2k_skeleton &s) { return to_mm(s.position); }

void split_depth(const uint16_t *packed, XnLabel *labels, XnDepthPixel *depth) {
    for (int i = 0; i < MAP_PIXELS; i++) {
        labels[i] = l2k_depth_player(packed[i]);
        depth[i] = l2k_depth_mm(packed[i]);
    }
}

void shrink_color(const uint8_t *bgrx, uint8_t *rgb) {
    const int stride = L2K_COLOR_WIDTH * 4;
    for (int y = 0; y < MAP_H; y++) {
        const uint8_t *a = bgrx + 2 * y * stride, *b = a + stride;
        for (int x = 0; x < MAP_W; x++, a += 8, b += 8, rgb += 3)
            for (int c = 0; c < 3; c++) rgb[2 - c] = (uint8_t)((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) / 4);
    }
}

XnPoint3D projective_to_world(XnPoint3D p) {
    return {(p.x - MAP_W / 2) * p.z / L2K_FOCAL_320, (MAP_H / 2 - p.y) * p.z / L2K_FOCAL_320, p.z};
}

XnPoint3D world_to_projective(XnPoint3D p) {
    if (p.z == 0) return {0, 0, 0};
    return {MAP_W / 2 + p.x * L2K_FOCAL_320 / p.z, MAP_H / 2 - p.y * L2K_FOCAL_320 / p.z, p.z};
}

XnFieldOfView field_of_view() { return {2 * atan((double)L2K_TAN_HALF_X), 2 * atan((double)L2K_TAN_HALF_Y)}; }

} // namespace xn
