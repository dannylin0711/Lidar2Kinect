/* Drives OpenNI.dll the way DANZ BASE's XtionSystem.exe does, or watches what the real one hands to the game.
 *   openni_probe [--check] [-t seconds] [--players n] [--sender exe [--jpeg file]] [--dll path]
 *   openni_probe --watch [-t seconds]     read the game's shared memory (docs/reference/games/danz-base.md section 2)
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xn_abi.h"

static int g_checks, g_failed;
#define CHECK(c)                                                              \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(c)) {                                                           \
            g_failed++;                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);               \
        }                                                                     \
    } while (0)

static const int kJoints[15] = {XN_SKEL_HEAD,       XN_SKEL_NECK,       XN_SKEL_TORSO,     XN_SKEL_LEFT_SHOULDER, XN_SKEL_LEFT_ELBOW,
                                XN_SKEL_LEFT_HAND,  XN_SKEL_RIGHT_SHOULDER, XN_SKEL_RIGHT_ELBOW, XN_SKEL_RIGHT_HAND, XN_SKEL_LEFT_HIP,
                                XN_SKEL_LEFT_KNEE,  XN_SKEL_LEFT_FOOT,  XN_SKEL_RIGHT_HIP, XN_SKEL_RIGHT_KNEE,    XN_SKEL_RIGHT_FOOT};

static HMODULE g_dll;
template <typename R, typename... A> static R call(const char *name, A... args) {
    typedef R(__cdecl * Fn)(A...);
    Fn f = (Fn)GetProcAddress(g_dll, name);
    if (!f) {
        printf("FAIL: OpenNI.dll has no %s\n", name);
        exit(1);
    }
    return f(args...);
}
#define XN(name, ...) call<XnStatus>(#name, __VA_ARGS__)

typedef void *H;
static H g_user_node;
static int g_new, g_lost, g_calibrated, g_shutdown, g_never;
static DWORD g_thread;

static void XN_CALLBACK on_new(void *node, XnUserID user, void *cookie) {
    CHECK(node == g_user_node && cookie == (void *)0x11 && GetCurrentThreadId() == g_thread);
    CHECK(user >= 1 && user <= 6);
    g_new++;
    CHECK(!call<XnBool>("xnIsSkeletonTracking", node, user));
    CHECK(XN(xnRequestSkeletonCalibration, node, user, (XnBool)0) == XN_STATUS_OK);
}
static void XN_CALLBACK on_lost(void *node, XnUserID user, void *cookie) {
    CHECK(node == g_user_node && cookie == (void *)0x22);
    g_lost++;
    CHECK(XN(xnStopSkeletonTracking, node, user) == XN_STATUS_OK); /* the game deselects after losing */
}
static void XN_CALLBACK on_complete(void *node, XnUserID user, int32_t status, void *cookie) {
    CHECK(cookie == (void *)0x33 && status == XN_CALIBRATION_STATUS_OK);
    g_calibrated++;
    CHECK(call<XnBool>("xnIsSkeletonCalibrated", node, user));
    CHECK(XN(xnStartSkeletonTracking, node, user) == XN_STATUS_OK);
}
static void XN_CALLBACK on_never(void *, XnUserID, void *) { g_never++; }
static void XN_CALLBACK on_shutdown(void *, void *) { g_shutdown++; }

static PROCESS_INFORMATION g_sender;
static bool start_sender(const char *exe, const char *jpeg, int players) {
    char cmd[1024];
    const char *port = getenv("L2K_PORT");
    snprintf(cmd, sizeof cmd, "\"%s\" -n %d -p %s %s%s%s 127.0.0.1", exe, players, port ? port : "24810", jpeg ? "-j \"" : "", jpeg ? jpeg : "",
             jpeg ? "\"" : "");
    STARTUPINFOA si = {sizeof si};
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &g_sender)) return false;
    return true;
}
static void stop_sender() {
    if (!g_sender.hProcess) return;
    TerminateProcess(g_sender.hProcess, 0);
    CloseHandle(g_sender.hProcess);
    CloseHandle(g_sender.hThread);
    g_sender.hProcess = NULL;
}

/* ---- the game's shared memory ---- */
static int watch(double seconds) {
    HANDLE map = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Global.XtionData");
    const uint8_t *m = map ? (const uint8_t *)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 614820) : NULL;
    if (!m) {
        printf("no Global.XtionData: is XtionSystem.exe (or the game) running?\n");
        return 1;
    }
    auto i32 = [&](int at) { return *(const int32_t *)(m + at); };
    auto f32 = [&](int at) { return *(const float *)(m + at); };
    for (int n = 0; n < seconds; n++) {
        unsigned lit = 0, user1 = 0, user2 = 0;
        for (int i = 0; i < 320 * 240; i++) {
            const uint8_t *rgb = m + 60 + i * 3, *u = m + 307260 + i * 4;
            lit += (rgb[0] | rgb[1] | rgb[2]) > 16;
            user1 += u[0] != 0;
            user2 += u[1] != 0;
        }
        printf("sensor %d, count %d, update %d ms, no player %.0f s, image %u%% lit, player pixels %u / %u\n", i32(0), i32(8), i32(12) / 1000,
               i32(16) / 1000.0, lit * 100 / 76800, user1, user2);
        for (int p = 0; p < 2; p++) {
            if (!i32(28 + 4 * p)) continue;
            printf("  %dP at (%.0f, %.0f, %.0f) mm:", p + 1, f32(36 + 12 * p), f32(40 + 12 * p), f32(44 + 12 * p));
            const int show[] = {0, 5, 8, 11, 14};
            const char *const names[] = {"head", "L hand", "R hand", "L foot", "R foot"};
            for (int k = 0; k < 5; k++) {
                int at = 614460 + 180 * p + 12 * show[k];
                printf(" %s (%.2f, %.2f)", names[k], f32(at), f32(at + 4));
            }
            printf("\n");
        }
        fflush(stdout);
        Sleep(1000);
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *sender = NULL, *jpeg = NULL, *dll = "OpenNI.dll";
    int players = 1;
    double seconds = 5;
    bool check = false, watching = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--check")) check = true;
        else if (!strcmp(argv[i], "--watch")) watching = true;
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) seconds = atof(argv[++i]);
        else if (!strcmp(argv[i], "--players") && i + 1 < argc) players = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sender") && i + 1 < argc) sender = argv[++i];
        else if (!strcmp(argv[i], "--jpeg") && i + 1 < argc) jpeg = argv[++i];
        else if (!strcmp(argv[i], "--dll") && i + 1 < argc) dll = argv[++i];
        else {
            fprintf(stderr, "usage: openni_probe [--check] [-t seconds] [--players n] [--sender exe [--jpeg file]] [--dll path]\n"
                            "       openni_probe --watch [-t seconds]\n");
            return 2;
        }
    }
    if (watching) return watch(seconds);

    g_dll = LoadLibraryA(dll);
    if (!g_dll) {
        printf("cannot load %s (%lu)\n", dll, GetLastError());
        return 1;
    }
    g_thread = GetCurrentThreadId();

    /* start-up, in the game's order */
    XnVersion v;
    CHECK(XN(xnGetVersion, &v) == XN_STATUS_OK && v.major == 1 && v.minor == 5 && v.maintenance == 7);
    H ctx = NULL, depth = NULL, image = NULL, user = NULL, query = NULL, errors = NULL, cb = NULL, cb_shutdown = NULL;
    CHECK(XN(xnInit, &ctx) == XN_STATUS_OK && ctx);
    CHECK(XN(xnContextRegisterForShutdown, ctx, on_shutdown, (void *)0, &cb_shutdown) == XN_STATUS_OK && cb_shutdown);
    CHECK(XN(xnSetGlobalMirror, ctx, (XnBool)1) == XN_STATUS_OK);
    H existing = NULL;
    CHECK(XN(xnFindExistingRefNodeByType, ctx, (int)XN_NODE_TYPE_DEPTH, &existing) != XN_STATUS_OK && !existing);
    CHECK(XN(xnNodeQueryAllocate, &query) == XN_STATUS_OK && query);
    CHECK(XN(xnEnumerationErrorsAllocate, &errors) == XN_STATUS_OK && errors);
    CHECK(XN(xnCreateAnyProductionTree, ctx, (int)XN_NODE_TYPE_DEPTH, query, &depth, errors) == XN_STATUS_OK && depth);
    CHECK(XN(xnCreateAnyProductionTree, ctx, (int)XN_NODE_TYPE_IMAGE, query, &image, errors) == XN_STATUS_OK && image);
    CHECK(XN(xnCreateAnyProductionTree, ctx, (int)XN_NODE_TYPE_USER, query, &user, errors) == XN_STATUS_OK && user);
    CHECK(XN(xnCreateAnyProductionTree, ctx, (int)XN_NODE_TYPE_GESTURE, query, &existing, errors) == XN_STATUS_NO_NODE_PRESENT);
    CHECK(!call<XnBool>("xnEnumerationErrorsIteratorIsValid", call<H>("xnEnumerationErrorsGetFirst", errors)));
    g_user_node = user;
    H back = call<H>("xnGetRefContextFromNodeHandle", depth);
    CHECK(back == ctx);
    call<void>("xnContextRelease", back);
    CHECK(call<XnBool>("xnIsTypeDerivedFrom", (int)XN_NODE_TYPE_DEPTH, (int)XN_NODE_TYPE_MAP_GENERATOR));
    CHECK(!call<XnBool>("xnIsTypeDerivedFrom", (int)XN_NODE_TYPE_USER, (int)XN_NODE_TYPE_MAP_GENERATOR));

    H list = NULL;
    int nodes = 0;
    CHECK(XN(xnEnumerateExistingNodes, ctx, &list) == XN_STATUS_OK && list);
    for (H it = call<H>("xnNodeInfoListGetFirst", list); call<XnBool>("xnNodeInfoListIteratorIsValid", it); it = call<H>("xnNodeInfoListGetNext", it)) {
        H info = call<H>("xnNodeInfoListGetCurrent", it);
        const XnProductionNodeDescription *d = call<const XnProductionNodeDescription *>("xnNodeInfoGetDescription", info);
        CHECK(d->type == XN_NODE_TYPE_DEPTH || d->type == XN_NODE_TYPE_IMAGE || d->type == XN_NODE_TYPE_USER);
        nodes++;
    }
    CHECK(nodes == 3);
    call<void>("xnNodeInfoListFree", list);

    CHECK(call<XnBool>("xnIsCapabilitySupported", user, "User::Skeleton"));
    CHECK(call<XnBool>("xnIsCapabilitySupported", user, "User::PoseDetection"));
    CHECK(XN(xnSetIntProperty, user, "SkeletonHeuristics", (uint64_t)255) == XN_STATUS_OK);
    CHECK(XN(xnSetSkeletonProfile, user, 2) == XN_STATUS_OK);
    CHECK(XN(xnSetSkeletonSmoothing, user, 0.5f) == XN_STATUS_OK);
    char pose[80] = "";
    char *poses[1] = {pose};
    uint32_t pose_count = call<uint32_t>("xnGetNumberOfPoses", user);
    CHECK(pose_count == 1 && XN(xnGetAllAvailablePoses, user, poses, (uint32_t)80, &pose_count) == XN_STATUS_OK && pose[0]);
    CHECK(call<XnBool>("xnIsCapabilitySupported", depth, "AlternativeViewPoint"));
    CHECK(call<XnBool>("xnIsViewPointSupported", depth, image));
    CHECK(XN(xnSetViewPoint, depth, image) == XN_STATUS_OK);

    H cb_new = NULL, cb_lost = NULL, cb_never = NULL;
    CHECK(XN(xnRegisterUserCallbacks, user, on_new, (XnUserHandler)NULL, (void *)0x11, &cb_new) == XN_STATUS_OK && cb_new);
    CHECK(XN(xnRegisterUserCallbacks, user, (XnUserHandler)NULL, on_lost, (void *)0x22, &cb_lost) == XN_STATUS_OK && cb_lost);
    CHECK(XN(xnRegisterUserCallbacks, user, on_never, on_never, (void *)0, &cb_never) == XN_STATUS_OK && cb_never);
    call<void>("xnUnregisterUserCallbacks", user, cb_never);
    CHECK(XN(xnRegisterToCalibrationComplete, user, on_complete, (void *)0x33, &cb) == XN_STATUS_OK && cb);
    CHECK(XN(xnStartGenerating, depth) == XN_STATUS_OK && XN(xnStartGenerating, image) == XN_STATUS_OK && XN(xnStartGenerating, user) == XN_STATUS_OK);

    XnMapOutputMode mode = {0, 0, 0};
    CHECK(XN(xnGetMapOutputMode, image, &mode) == XN_STATUS_OK && mode.x_res == 320 && mode.y_res == 240);

    /* without a sender: a sensor that sees nobody */
    for (int i = 0; i < 3; i++) CHECK(XN(xnWaitNoneUpdateAll, ctx) == XN_STATUS_OK);
    CHECK(XN(xnGetGlobalErrorState, ctx) == XN_STATUS_OK && call<uint16_t>("xnGetNumberOfUsers", user) == 0);
    CHECK(call<const void *>("xnGetImageMap", image) != NULL);

    if (sender && !start_sender(sender, jpeg, players)) {
        printf("cannot start %s\n", sender);
        return 1;
    }

    XnOutputMetaData out = {};
    XnMapMetaData map = {};
    XnImageMetaData scene = {};
    map.output = &out;
    scene.map = &map;
    LARGE_INTEGER freq, a, b;
    QueryPerformanceFrequency(&freq);
    double worst = 0;
    unsigned updates = 0, tracked_frames = 0, good_frames = 0, labelled = 0, lit = 0;
    ULONGLONG start = GetTickCount64(), said = start;
    while (GetTickCount64() - start < seconds * 1000) {
        QueryPerformanceCounter(&a);
        XnStatus st = XN(xnWaitNoneUpdateAll, ctx);
        QueryPerformanceCounter(&b);
        double ms = (b.QuadPart - a.QuadPart) * 1000.0 / freq.QuadPart;
        if (ms > worst) worst = ms;
        if (st != XN_STATUS_OK) CHECK(!"xnWaitNoneUpdateAll");
        updates++;

        const uint8_t *rgb = call<const uint8_t *>("xnGetImageMap", image);
        for (int i = 0; i < 320 * 240 * 3; i += 997)
            if (rgb[i] > 16) {
                lit++;
                break;
            }
        CHECK(XN(xnGetUserPixels, user, (XnUserID)0, &scene) == XN_STATUS_OK);
        CHECK(scene.map == &map && map.output == &out && map.res[0] == 320 && map.res[1] == 240 && out.data_size == 153600);

        XnUserID ids[6];
        uint16_t count = 6;
        CHECK(XN(xnGetUsers, user, ids, &count) == XN_STATUS_OK);
        bool show = GetTickCount64() - said >= 1000;
        if (show) said = GetTickCount64();
        for (int k = 0; k < count; k++) {
            if (!call<XnBool>("xnIsSkeletonTracking", user, ids[k])) continue;
            tracked_frames++;
            const XnLabel *labels = (const XnLabel *)scene.data;
            for (int i = 0; i < 320 * 240; i++)
                if (labels[i] == ids[k]) {
                    labelled++;
                    break;
                }
            XnPoint3D com;
            CHECK(XN(xnGetUserCoM, user, ids[k], &com) == XN_STATUS_OK);
            XnSkeletonJointTransformation j[XN_SKEL_JOINT_END] = {};
            for (int joint : kJoints) {
                CHECK(call<XnBool>("xnIsJointAvailable", user, joint));
                CHECK(XN(xnGetSkeletonJoint, user, ids[k], joint, &j[joint]) == XN_STATUS_OK);
            }
            XnSkeletonJointPosition none;
            CHECK(!call<XnBool>("xnIsJointAvailable", user, 4) && XN(xnGetSkeletonJointPosition, user, ids[k], 4, &none) != XN_STATUS_OK);
            const XnPoint3D &head = j[XN_SKEL_HEAD].position.position, &torso = j[XN_SKEL_TORSO].position.position;
            const XnPoint3D &foot = j[XN_SKEL_LEFT_FOOT].position.position;
            /* the synthetic player faces the sensor 2.5 m away: upright, own left at -x */
            bool good = com.z > 1700 && com.z < 3100 && head.y > torso.y + 200 && torso.y > foot.y + 400 && j[XN_SKEL_TORSO].position.confidence > 0.5f &&
                        j[XN_SKEL_LEFT_SHOULDER].position.position.x < j[XN_SKEL_RIGHT_SHOULDER].position.position.x;
            good_frames += good;
            if (show)
                printf("user %u at (%.0f, %.0f, %.0f) mm, L hand (%.0f, %.0f), R hand (%.0f, %.0f)\n", ids[k], com.x, com.y, com.z,
                       j[XN_SKEL_LEFT_HAND].position.position.x, j[XN_SKEL_LEFT_HAND].position.position.y, j[XN_SKEL_RIGHT_HAND].position.position.x,
                       j[XN_SKEL_RIGHT_HAND].position.position.y);
        }
        Sleep(16);
    }
    printf("updates %u (worst %.2f ms), new users %d, calibrated %d, tracked user frames %u (%u good, %u labelled), lit images %u\n", updates, worst, g_new,
           g_calibrated, tracked_frames, good_frames, labelled, lit);
    if (check) {
        CHECK(g_new == players && g_calibrated == players && g_lost == 0 && g_never == 0);
        CHECK(tracked_frames > (unsigned)(20 * players) && good_frames == tracked_frames && labelled > tracked_frames * 9 / 10);
        CHECK(!jpeg || lit > 20);
        CHECK(worst < 16.0); /* the game restarts the sensor process above 16 ms */

        stop_sender();
        start = GetTickCount64();
        while (GetTickCount64() - start < 5000 && g_lost < players) {
            XN(xnWaitAndUpdateAll, ctx);
        }
        CHECK(g_lost == players && call<uint16_t>("xnGetNumberOfUsers", user) == 0);
    }
    stop_sender();

    /* shutdown, in the game's order */
    call<void>("xnUnregisterUserCallbacks", user, cb_new);
    call<void>("xnUnregisterUserCallbacks", user, cb_lost);
    call<void>("xnUnregisterFromCalibrationComplete", user, cb);
    CHECK(XN(xnStopGeneratingAll, ctx) == XN_STATUS_OK && !call<XnBool>("xnIsGenerating", depth));
    call<void>("xnProductionNodeRelease", depth);
    CHECK(XN(xnFindExistingRefNodeByType, ctx, (int)XN_NODE_TYPE_DEPTH, &existing) != XN_STATUS_OK);
    call<void>("xnContextRelease", ctx);
    CHECK(g_shutdown == 1);
    /* a finalizer after the shutdown */
    call<void>("xnContextRelease", call<H>("xnGetRefContextFromNodeHandle", user));
    call<void>("xnProductionNodeRelease", user);
    CHECK(g_shutdown == 1);

    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
