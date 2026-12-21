/* Lidar2Kinect - the virtual Kinect camera, its depth + player index image, and the D1 depth codec.
 * Conventions: docs/reference/coordinates.md section 2-3. */
#ifndef L2K_DEPTH_H
#define L2K_DEPTH_H

#include "l2k_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* NUI_CAMERA_SKELETON_TO_DEPTH_IMAGE_MULTIPLIER_320x240 */
#define L2K_FOCAL_320 285.63f
/* tan of the half field of view: 160/285.63 and 120/285.63 (58.5 x 45.6 degrees) */
#define L2K_TAN_HALF_X (160.0f / L2K_FOCAL_320)
#define L2K_TAN_HALF_Y (120.0f / L2K_FOCAL_320)

/* ---- geometry between the source camera and the virtual Kinect ---- */

/* The source camera's intrinsics divided by its image size (fxn = fx/width, ...); origin top-left, y down. */
typedef struct l2k_src_camera {
    float fxn, fyn, cxn, cyn;
} l2k_src_camera;

/* The device's roll in quarter turns (0 = the image's up is up, 1 = its right, 2 = its down, 3 = its left),
 * from world up in source camera space. */
int l2k_quadrant_from_up(float up_x, float up_y);

/* Source camera space -> Kinect skeleton space, for a point or a direction. */
l2k_vec3 l2k_camera_to_kinect(l2k_vec3 p_camera, int quadrant);

/* Normalised virtual image position (un,vn in 0..1, origin top-left of the mirrored Kinect image)
 * -> normalised source image position (may fall outside 0..1: the source does not see that ray). */
void l2k_virtual_to_source(const l2k_src_camera *cam, int quadrant, float un, float vn, float *sx, float *sy);

/* Skeleton space point -> depth image pixel of a w x h virtual image (NuiTransformSkeletonToDepthImage).
 * Returns 0 if the point is not in front of the sensor. u/v may be outside the image. */
int l2k_skeleton_to_depth_pixel(l2k_vec3 p, int w, int h, float *u, float *v);

/* ---- building the depth + player index image ---- */

typedef struct l2k_depth_source {
    const float *depth_m; /* metres along the optical axis; <= 0 or NaN = unknown. May be NULL. */
    int depth_w, depth_h;
    size_t depth_stride;  /* bytes per row */
    const uint8_t *mask;  /* person segmentation, registered to the same image. May be NULL. */
    int mask_w, mask_h;
    size_t mask_stride;
    uint8_t mask_threshold; /* a pixel is "player" when mask >= threshold */
    uint8_t player_index;   /* 1..6 written on player pixels (single-player sources) */
    uint8_t players_only;   /* nonzero: depth is kept only on player pixels */
    float fallback_depth_m; /* > 0: depth given to player pixels whose depth is unknown (no depth map) */
} l2k_depth_source;

/* Resample the source into the virtual Kinect depth image (out_w x out_h packed uint16).
 * Depth outside L2K_DEPTH_MIN_MM..L2K_DEPTH_MAX_MM becomes 0, like the NUI default range. */
void l2k_depth_render(const l2k_depth_source *src, const l2k_src_camera *cam, int quadrant,
                      uint16_t *out, int out_w, int out_h);

/* Draws every tracked skeleton as a capsule figure (player index = slot + 1). The image is cleared first unless
 * `keep`, which composites over it (the nearer pixel wins). */
void l2k_depth_rasterize(const l2k_skeleton_frame *frame, uint16_t *out, int w, int h, int keep);

/* ---- depth codec D1 (docs/reference/protocol.md section 5) ---- */
size_t l2k_depth_d1_bound(size_t pixel_count);
/* Returns the encoded size, or 0 if `cap` is too small. */
size_t l2k_depth_d1_encode(const uint16_t *pixels, size_t pixel_count, uint8_t *out, size_t cap);
/* Returns L2K_OK (0) or a negative value if the stream is malformed. */
int l2k_depth_d1_decode(const uint8_t *in, size_t len, uint16_t *pixels, size_t pixel_count);

#ifdef __cplusplus
}
#endif

#endif /* L2K_DEPTH_H */
