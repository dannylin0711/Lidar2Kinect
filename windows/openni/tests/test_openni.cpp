/* xn_map.cpp: joints, labels, colour, projection. */
#include "xn_map.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_checks, g_failed;
#define CHECK(c)                                                              \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(c)) {                                                           \
            g_failed++;                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);               \
        }                                                                     \
    } while (0)

static bool near_to(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static l2k_skeleton_frame synth() {
    l2k_mapper m;
    l2k_src_body body;
    l2k_skeleton_frame f;
    l2k_mapper_init(&m, NULL);
    l2k_synth_body(0.0, 0, 1, &body);
    l2k_mapper_map(&m, &body, 1, l2k_vec3{0, 1, 0}, 0, 0, L2K_SOURCE_SYNTHETIC, &f);
    return f;
}

static void test_joints() {
    l2k_skeleton_frame f = synth();
    l2k_skeleton &s = f.skeletons[0];
    XnSkeletonJointPosition p, l, r;
    int available = 0;
    for (int j = 0; j < XN_SKEL_JOINT_END + 5; j++) {
        CHECK(xn::map_joint(s, j, &p) == xn::joint_available(j));
        available += xn::joint_available(j);
    }
    CHECK(available == 15);

    CHECK(xn::map_joint(s, XN_SKEL_RIGHT_HAND, &p));
    CHECK(near_to(p.position.x, s.joints[L2K_JOINT_HAND_RIGHT].x * 1000, 0.01f) && near_to(p.position.z, s.joints[L2K_JOINT_HAND_RIGHT].z * 1000, 0.01f));
    CHECK(p.confidence == 1.0f);

    /* a player facing the sensor: own left at -x, own right at +x */
    xn::map_joint(s, XN_SKEL_LEFT_SHOULDER, &l);
    xn::map_joint(s, XN_SKEL_RIGHT_SHOULDER, &r);
    CHECK(l.position.x < r.position.x);

    /* the game's scale: from the torso, the shoulder line is 1 up and the hip line 1 down */
    XnSkeletonJointPosition t, hl, hr;
    xn::map_joint(s, XN_SKEL_TORSO, &t);
    xn::map_joint(s, XN_SKEL_LEFT_HIP, &hl);
    xn::map_joint(s, XN_SKEL_RIGHT_HIP, &hr);
    float up = (l.position.y + r.position.y) / 2 - t.position.y, down = t.position.y - (hl.position.y + hr.position.y) / 2;
    CHECK(up > 100 && near_to(up, down, 0.1f));

    s.joint_state[L2K_JOINT_HAND_RIGHT] = L2K_JOINT_INFERRED;
    s.joint_state[L2K_JOINT_FOOT_LEFT] = L2K_JOINT_NOT_TRACKED;
    s.joint_state[L2K_JOINT_SPINE] = L2K_JOINT_INFERRED;
    CHECK(xn::map_joint(s, XN_SKEL_RIGHT_HAND, &p) && p.confidence == 0.5f);
    CHECK(xn::map_joint(s, XN_SKEL_LEFT_FOOT, &p) && p.confidence == 0.0f);
    CHECK(xn::map_joint(s, XN_SKEL_TORSO, &p) && p.confidence == 1.0f);

    XnPoint3D com = xn::map_com(s);
    CHECK(near_to(com.z, s.position.z * 1000, 0.01f));
}

static void test_images() {
    static uint16_t packed[xn::MAP_PIXELS];
    static XnLabel labels[xn::MAP_PIXELS];
    static XnDepthPixel depth[xn::MAP_PIXELS];
    packed[0] = l2k_depth_pack(2500, 1);
    packed[xn::MAP_PIXELS - 1] = l2k_depth_pack(3100, 6);
    xn::split_depth(packed, labels, depth);
    CHECK(labels[0] == 1 && depth[0] == 2500 && labels[1] == 0 && depth[1] == 0);
    CHECK(labels[xn::MAP_PIXELS - 1] == 6 && depth[xn::MAP_PIXELS - 1] == 3100);

    static uint8_t bgrx[L2K_COLOR_WIDTH * L2K_COLOR_HEIGHT * 4], rgb[xn::MAP_PIXELS * 3];
    /* top left: the four pixels of one output pixel; bottom right: a plain colour */
    const int stride = L2K_COLOR_WIDTH * 4;
    bgrx[0] = 100, bgrx[4] = 104, bgrx[stride] = 108, bgrx[stride + 4] = 112; /* blue */
    for (int y = 478; y < 480; y++)
        for (int x = 638; x < 640; x++) memcpy(&bgrx[y * stride + x * 4], "\x0a\x14\x1e\xff", 4);
    xn::shrink_color(bgrx, rgb);
    CHECK(rgb[0] == 0 && rgb[1] == 0 && rgb[2] == 106);
    const uint8_t *last = rgb + sizeof rgb - 3;
    CHECK(last[0] == 0x1e && last[1] == 0x14 && last[2] == 0x0a);
}

static void test_projection() {
    XnPoint3D p = {250, -400, 2500};
    XnPoint3D q = xn::world_to_projective(p), back = xn::projective_to_world(q);
    float u, v;
    CHECK(l2k_skeleton_to_depth_pixel(l2k_vec3{0.25f, -0.4f, 2.5f}, xn::MAP_W, xn::MAP_H, &u, &v));
    CHECK(near_to(q.x, u, 0.01f) && near_to(q.y, v, 0.01f));
    CHECK(near_to(back.x, p.x, 0.01f) && near_to(back.y, p.y, 0.01f) && back.z == p.z);
    XnFieldOfView fov = xn::field_of_view();
    CHECK(fov.h > 1.0 && fov.h < 1.05 && fov.v > 0.78 && fov.v < 0.82);
}

int main() {
    test_joints();
    test_images();
    test_projection();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
