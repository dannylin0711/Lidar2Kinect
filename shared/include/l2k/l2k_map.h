/* Lidar2Kinect - the mapper: body source -> Kinect skeleton frame and 30-joint body; joint smoothing.
 * Conventions: docs/reference/coordinates.md section 4, section 4b, section 5. */
#ifndef L2K_MAP_H
#define L2K_MAP_H

#include "l2k_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Source joints. LEFT / RIGHT are the person's own left / right. */
enum {
    L2K_SRC_PELVIS = 0,     /* centre between the hip joints (optional if both hips are given) */
    L2K_SRC_NECK = 1,       /* base of the neck, between the shoulders */
    L2K_SRC_HEAD = 2,       /* centre of the head */
    L2K_SRC_SHOULDER_LEFT = 3,
    L2K_SRC_ELBOW_LEFT = 4,
    L2K_SRC_WRIST_LEFT = 5,
    L2K_SRC_HAND_LEFT = 6,  /* centre of the palm (optional) */
    L2K_SRC_SHOULDER_RIGHT = 7,
    L2K_SRC_ELBOW_RIGHT = 8,
    L2K_SRC_WRIST_RIGHT = 9,
    L2K_SRC_HAND_RIGHT = 10,
    L2K_SRC_HIP_LEFT = 11,  /* head of the femur */
    L2K_SRC_KNEE_LEFT = 12,
    L2K_SRC_ANKLE_LEFT = 13,
    L2K_SRC_TOE_LEFT = 14,  /* ball of the foot (optional) */
    L2K_SRC_HIP_RIGHT = 15,
    L2K_SRC_KNEE_RIGHT = 16,
    L2K_SRC_ANKLE_RIGHT = 17,
    L2K_SRC_TOE_RIGHT = 18,
    /* optional face and hand points: only for the 30-joint body */
    L2K_SRC_NOSE = 19,
    L2K_SRC_EYE_LEFT = 20,
    L2K_SRC_EYE_RIGHT = 21,
    L2K_SRC_EAR_LEFT = 22,
    L2K_SRC_EAR_RIGHT = 23,
    L2K_SRC_HAND_TIP_LEFT = 24, /* tip of the middle finger */
    L2K_SRC_THUMB_LEFT = 25,    /* tip of the thumb */
    L2K_SRC_HAND_TIP_RIGHT = 26,
    L2K_SRC_THUMB_RIGHT = 27,
    L2K_SRC_JOINT_COUNT = 28
};
/* Source joints 0 .. L2K_SRC_SKELETON_COUNT-1 make the Kinect v1 skeleton. */
#define L2K_SRC_SKELETON_COUNT 19

/* Body joints the Kinect v1 skeleton has no place for: neck, hand tips, thumbs, nose, eyes, ears. */
#define L2K_BODY_EXTRA_COUNT 10

/* One body in source camera space (ARKit's): +x image right, +y image up, +z towards the viewer; metres. */
typedef struct l2k_src_body {
    uint32_t tracking_id;                   /* stable per person; 0 = let the mapper number it */
    l2k_vec3 p[L2K_SRC_JOINT_COUNT];
    uint8_t conf[L2K_SRC_JOINT_COUNT];      /* 0 = missing, 1 = low confidence / estimated, 2 = tracked */
} l2k_src_body;

/* Mapper settings. The joint-placement defaults are estimates (docs/reference/coordinates.md section 6). */
typedef struct l2k_map_params {
    float hip_center_lift;  /* HIP_CENTER = pelvis + lift * (neck - pelvis) */
    float spine_fraction;   /* SPINE      = pelvis + fraction * (neck - pelvis) */
    float hand_extension;   /* no hand joint: HAND = wrist + extension * (wrist - elbow) */
    float foot_length;      /* no toe joint: FOOT = ankle + length * facing - drop * up (metres) */
    float foot_drop;
    float ankle_height;     /* ankle / toe joint height above the floor, for the floor estimate (metres) */
    float toe_height;
    float clip_margin;      /* a joint beyond margin * half field of view sets a CLIPPED_* bit */
    /* upper-body mode: legs are a standing pose (section 4 "Upper-body mode") */
    uint8_t upper_body;
    float upper_torso_ratio; /* neck-to-pelvis length = ratio * shoulder width, when the source gives no pelvis */
    float upper_hip_ratio;   /* hip joint to pelvis centre = ratio * shoulder width */
    float upper_leg_ratio;   /* hip-to-ankle length = ratio * neck-to-pelvis length */
    /* dropouts and identity (section 4 "Dropouts and identity") */
    float hold_seconds;      /* a lost body keeps being reported, frozen, for this long */
    uint8_t keep_identity;   /* a body that comes back gets the slot and tracking id it had */
    float identity_seconds;  /* how long an absent player's identity is kept; 0 = for the mapper's lifetime */
    /* play-area fit (section 4 "Play area") */
    uint8_t fit_play_area;
    float area_near, area_far; /* horizontal distance from the sensor, metres */
    float area_half_width;     /* sideways from the sensor's axis, metres */
    float area_hip_min, area_hip_max; /* hip height above the reported floor, metres */
    /* normalising onto the game's standing points (section 4 "Normalising"); replaces the fit when on */
    uint8_t normalize;
    uint8_t norm_players;      /* 1 or 2 */
    float norm_distance;       /* metres in front of the sensor */
    float norm_spacing;        /* two players: each this far either side of the middle, metres */
    float norm_follow_seconds; /* time constant of the standing point following the player; 0 = hips pinned */
    float norm_reach;          /* furthest a player is reported from the standing point, metres */
} l2k_map_params;

void l2k_map_params_default(l2k_map_params *params);

/* The games a receiver can feed; each has its own play area and standing point. */
enum {
    L2K_GAME_DANCE_EVOLUTION = 0,
    L2K_GAME_DANCEAROUND = 1,
    L2K_GAME_DANZ_BASE = 2
};

/* DanceAround for L2K_CONSUMER_VP4U, DANZ BASE for L2K_CONSUMER_OPENNI, else Dance Evolution. */
int l2k_game_of_consumer(uint8_t consumer_kind);

/* Sets the play area and standing point (area_*, norm_distance, norm_spacing, norm_reach) of `game`. */
void l2k_map_params_set_game(l2k_map_params *params, int game);

typedef struct l2k_mapper {
    l2k_map_params params;
    uint32_t frame_number;
    uint32_t slot_id[L2K_SKELETON_SLOTS]; /* source id bound to each slot now, 0 = none */
    uint32_t out_id[L2K_SKELETON_SLOTS];  /* the tracking id each slot reports, 0 = no identity */
    uint32_t next_out_id;
    uint64_t last_seen_us[L2K_SKELETON_SLOTS]; /* when the slot's body was last tracked */
    uint8_t has_last[L2K_SKELETON_SLOTS];
    l2k_skeleton last[L2K_SKELETON_SLOTS];     /* its last tracked skeleton */
    float sensor_height;                  /* metres above the floor */
    int floor_valid;
    int floor_fixed;
    /* each slot's skeleton before the fit / normalising moved it: where the body is in the camera picture */
    l2k_skeleton picture[L2K_SKELETON_SLOTS];
    /* normalising: each slot's standing point in the room (level frame) and its side */
    struct {
        float x, z;
        uint8_t valid;
        int8_t side; /* two players: -1 / +1, 0 = not decided */
    } anchor[L2K_SKELETON_SLOTS];
    uint64_t norm_last_us;
    /* each joint's last known offset from its parent, used while the source loses it */
    struct {
        l2k_vec3 offset[L2K_JOINT_COUNT];
        uint8_t valid[L2K_JOINT_COUNT];
    } memory[L2K_SKELETON_SLOTS];
    /* the extra body joints of the last mapped frame, and of the last tracked skeleton (for the hold) */
    struct {
        l2k_vec3 p[L2K_BODY_EXTRA_COUNT];
        uint8_t state[L2K_BODY_EXTRA_COUNT];
    } extra[L2K_SKELETON_SLOTS], last_extra[L2K_SKELETON_SLOTS];
} l2k_mapper;

/* params may be NULL for the defaults. */
void l2k_mapper_init(l2k_mapper *m, const l2k_map_params *params);

/* A measured sensor height above the floor; <= 0 returns to estimating it from the feet. */
void l2k_mapper_set_floor(l2k_mapper *m, float sensor_height_m);

/* Builds the next skeleton frame.
 *   up_camera : world up (opposite to gravity) in source camera space
 *   quadrant  : device roll in quarter turns (l2k_quadrant_from_up) */
void l2k_mapper_map(l2k_mapper *m, const l2k_src_body *bodies, int body_count, l2k_vec3 up_camera,
                    int quadrant, uint64_t timestamp_us, uint8_t source_kind, l2k_skeleton_frame *out);

/* The 30-joint body of `frame`, the frame l2k_mapper_map just produced: the source's face and hand points where it
 * gave them, placed from the skeleton where not (always placed if `frame` is not the mapper's last). */
void l2k_mapper_body_frame(const l2k_mapper *m, const l2k_skeleton_frame *frame, l2k_body_frame *out);

/* The 30-joint body of any skeleton frame, the ten extra joints placed from the skeleton and INFERRED. */
void l2k_body_frame_from_skeleton(const l2k_skeleton_frame *frame, l2k_body_frame *out);
/* The same for one slot; `up` is the frame's up vector. */
void l2k_body_from_skeleton(const l2k_skeleton *skeleton, l2k_vec3 up, l2k_body *out);

/* Sensor tilt in degrees from `up`, positive = looking upwards (NuiCameraElevationGetAngle). */
float l2k_elevation_degrees(l2k_vec3 up);

/* ---- joint smoothing: the Holt double-exponential filter of NuiTransformSmooth (section 5) ---- */
typedef struct l2k_smooth_params {
    float smoothing;            /* 0..1 */
    float correction;           /* 0..1 */
    float prediction;           /* frames */
    float jitter_radius;        /* metres */
    float max_deviation_radius; /* metres */
} l2k_smooth_params;

typedef struct l2k_smoother {
    struct {
        uint32_t tracking_id;
        struct {
            l2k_vec3 raw, filtered, trend;
            uint32_t count;
        } joint[L2K_JOINT_COUNT];
    } slot[L2K_SKELETON_SLOTS];
} l2k_smoother;

/* The NUI defaults, also what Dance Evolution passes: 0.5, 0.5, 0.5, 0.05, 0.04. */
void l2k_smooth_params_default(l2k_smooth_params *params);
void l2k_smoother_init(l2k_smoother *s);
/* Filters the joints of every tracked skeleton of `frame` in place. */
void l2k_smoother_apply(l2k_smoother *s, l2k_skeleton_frame *frame, const l2k_smooth_params *params);

#ifdef __cplusplus
}
#endif

#endif /* L2K_MAP_H */
