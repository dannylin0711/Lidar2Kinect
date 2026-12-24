/* The part of OpenNI 1.5's C interface this DLL implements: x86, functions cdecl, callbacks stdcall.
 * Written from the declarations in the game's managed wrapper (docs/reference/games/danz-base.md section 3). */
#ifndef XN_ABI_H
#define XN_ABI_H

#include <stdint.h>

typedef uint32_t XnStatus;
typedef uint32_t XnBool;
typedef uint32_t XnUserID; /* 1.. ; 0 = every user (xnGetUserPixels) */
typedef uint16_t XnLabel;
typedef uint16_t XnDepthPixel; /* millimetres */

enum : XnStatus {
    XN_STATUS_OK = 0,
    XN_STATUS_ERROR = 0x10001,
    XN_STATUS_NULL_INPUT_PTR = 0x10004,
    XN_STATUS_NULL_OUTPUT_PTR = 0x10005,
    XN_STATUS_OUTPUT_BUFFER_OVERFLOW = 0x10007,
    XN_STATUS_NO_MATCH = 0x1000A,
    XN_STATUS_NOT_IMPLEMENTED = 0x1000E,
    XN_STATUS_BAD_PARAM = 0x10015,
    XN_STATUS_NO_NODE_PRESENT = 0x1001D,
    XN_STATUS_NO_SUCH_PROPERTY = 0x10024,
    XN_STATUS_NO_SUCH_USER = 0x1002B,
    XN_STATUS_USER_IS_NOT_BEING_TRACKED = 0x1002C,
    XN_STATUS_JOINT_IS_NOT_ACTIVE = 0x1002D
};

enum {
    XN_NODE_TYPE_DEVICE = 1,
    XN_NODE_TYPE_DEPTH = 2,
    XN_NODE_TYPE_IMAGE = 3,
    XN_NODE_TYPE_AUDIO = 4,
    XN_NODE_TYPE_IR = 5,
    XN_NODE_TYPE_USER = 6,
    XN_NODE_TYPE_RECORDER = 7,
    XN_NODE_TYPE_PLAYER = 8,
    XN_NODE_TYPE_GESTURE = 9,
    XN_NODE_TYPE_SCENE = 10,
    XN_NODE_TYPE_HANDS = 11,
    XN_NODE_TYPE_CODEC = 12,
    XN_NODE_TYPE_PRODUCTION_NODE = 13,
    XN_NODE_TYPE_GENERATOR = 14,
    XN_NODE_TYPE_MAP_GENERATOR = 15,
    XN_NODE_TYPE_SCRIPT = 16
};

enum {
    XN_PIXEL_FORMAT_RGB24 = 1,
    XN_PIXEL_FORMAT_GRAYSCALE_16_BIT = 4
};

enum {
    XN_CALIBRATION_STATUS_OK = 0
};

/* Skeleton joints. NITE provides the 15 named here; LEFT / RIGHT are the player's own with mirroring on. */
enum {
    XN_SKEL_HEAD = 1,
    XN_SKEL_NECK = 2,
    XN_SKEL_TORSO = 3,
    XN_SKEL_LEFT_SHOULDER = 6,
    XN_SKEL_LEFT_ELBOW = 7,
    XN_SKEL_LEFT_HAND = 9,
    XN_SKEL_RIGHT_SHOULDER = 12,
    XN_SKEL_RIGHT_ELBOW = 13,
    XN_SKEL_RIGHT_HAND = 15,
    XN_SKEL_LEFT_HIP = 17,
    XN_SKEL_LEFT_KNEE = 18,
    XN_SKEL_LEFT_FOOT = 20,
    XN_SKEL_RIGHT_HIP = 21,
    XN_SKEL_RIGHT_KNEE = 22,
    XN_SKEL_RIGHT_FOOT = 24,
    XN_SKEL_JOINT_END = 25
};

#pragma pack(push, 1)
struct XnVersion {
    uint8_t major, minor;
    uint16_t maintenance;
    uint32_t build;
};
struct XnProductionNodeDescription {
    int32_t type;
    char vendor[80];
    char name[80];
    XnVersion version;
};
struct XnMapOutputMode {
    uint32_t x_res, y_res, fps;
};
struct XnFieldOfView { /* radians */
    double h, v;
};
struct XnPoint3D { /* millimetres: +x image right, +y up, +z away from the sensor */
    float x, y, z;
};
struct XnSkeletonJointPosition {
    XnPoint3D position;
    float confidence; /* 0, 0.5 or 1 */
};
struct XnSkeletonJointOrientation {
    float m[9];
    float confidence;
};
struct XnSkeletonJointTransformation {
    XnSkeletonJointPosition position;
    XnSkeletonJointOrientation orientation;
};

struct XnOutputMetaData {
    uint64_t timestamp; /* microseconds */
    uint32_t frame_id;
    uint32_t data_size;
    XnBool is_new;
};
struct XnMapMetaData {
    XnOutputMetaData *output;
    uint32_t res[2], offset[2], full_res[2];
    int32_t pixel_format;
    uint32_t fps;
};
struct XnImageMetaData { /* also XnSceneMetaData, with user labels as data */
    XnMapMetaData *map;
    const void *data;
};
struct XnDepthMetaData {
    XnMapMetaData *map;
    const XnDepthPixel *data;
    uint16_t z_res;
};
#pragma pack(pop)

static_assert(sizeof(XnProductionNodeDescription) == 172, "XnProductionNodeDescription");
static_assert(sizeof(XnSkeletonJointTransformation) == 56, "XnSkeletonJointTransformation");

#define XN_CALLBACK __stdcall
typedef void(XN_CALLBACK *XnUserHandler)(void *node, XnUserID user, void *cookie);
typedef void(XN_CALLBACK *XnCalibrationEnd)(void *node, XnUserID user, XnBool success, void *cookie);
typedef void(XN_CALLBACK *XnCalibrationComplete)(void *node, XnUserID user, int32_t status, void *cookie);
typedef void(XN_CALLBACK *XnContextShuttingDown)(void *context, void *cookie);

#endif /* XN_ABI_H */
