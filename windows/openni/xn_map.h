/* Kinect skeleton space and images -> what OpenNI + NITE report. No Windows dependency. */
#ifndef XN_MAP_H
#define XN_MAP_H

#include "xn_abi.h"

extern "C" {
#include "l2k/l2k.h"
}

namespace xn {

enum { MAP_W = L2K_DEPTH_WIDTH, MAP_H = L2K_DEPTH_HEIGHT, MAP_PIXELS = MAP_W * MAP_H };

bool joint_available(int joint);

/* One joint of a tracked skeleton, in millimetres. False if NITE has no such joint. */
bool map_joint(const l2k_skeleton &s, int joint, XnSkeletonJointPosition *out);
XnPoint3D map_com(const l2k_skeleton &s);

/* Packed depth (l2k_types.h) -> user labels (skeleton slot + 1) and depth in millimetres. */
void split_depth(const uint16_t *packed, XnLabel *labels, XnDepthPixel *depth);
/* 640x480 BGRX -> 320x240 RGB24, averaging 2x2 pixels. */
void shrink_color(const uint8_t *bgrx, uint8_t *rgb);

/* Depth pixel (x, y in pixels, z in millimetres) <-> millimetres. */
XnPoint3D projective_to_world(XnPoint3D p);
XnPoint3D world_to_projective(XnPoint3D p);
XnFieldOfView field_of_view();

} // namespace xn

#endif /* XN_MAP_H */
