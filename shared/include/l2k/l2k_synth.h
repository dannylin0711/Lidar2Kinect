/* Lidar2Kinect - a deterministic dancing figure in source camera space, for running without a camera. */
#ifndef L2K_SYNTH_H
#define L2K_SYNTH_H

#include "l2k_map.h"

#ifdef __cplusplus
extern "C" {
#endif

/* World up in source camera space for the synthetic scene (a level camera, native landscape). */
#define L2K_SYNTH_UP_X 0.0f
#define L2K_SYNTH_UP_Y 1.0f
#define L2K_SYNTH_UP_Z 0.0f
/* The synthetic camera is this high above the floor (metres). */
#define L2K_SYNTH_CAMERA_HEIGHT 1.0f

/* A camera placed like Dance Evolution's cabinet Kinect, ~2 m up; the tilt centres a player 2.5 m away
 * (chosen for framing, not measured on a cabinet). l2k_fake_sender's default scene. */
#define L2K_SYNTH_CABINET_HEIGHT 2.0f
#define L2K_SYNTH_CABINET_TILT (-24.0f)

/* Player `player` (0 or 1 of `players`) at t seconds: a 1.7 m figure 2.5 m away, every joint tracked,
 * seen by a level camera L2K_SYNTH_CAMERA_HEIGHT up. */
void l2k_synth_body(double t, int player, int players, l2k_src_body *out);

/* The same figure seen by a camera `camera_height` metres above the floor, pitched by `tilt_deg`
 * (negative = looking down), at the same horizontal distance. tilt 0 and height
 * L2K_SYNTH_CAMERA_HEIGHT give exactly l2k_synth_body. */
void l2k_synth_body_at(double t, int player, int players, float camera_height, float tilt_deg, l2k_src_body *out);
/* World up in source camera space for a camera pitched by `tilt_deg`: (0, cos, -sin). */
l2k_vec3 l2k_synth_up(float tilt_deg);

#ifdef __cplusplus
}
#endif

#endif /* L2K_SYNTH_H */
