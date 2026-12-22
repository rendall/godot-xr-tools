// Optional visual reference for the Steam Frame grip test. Runs independently
// of the scene. The controller supplies the center and the HMD supplies the
// plane orientation. Nothing is written to disk and the overlay takes no input.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <openvr.h>
#include <thread>

using namespace std::chrono;
using Mat = vr::HmdMatrix34_t;
static Mat mul(const Mat &a, const Mat &b) {
    Mat r{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++) {
            r.m[i][j] = (j == 3 ? a.m[i][3] : 0.f);
            for (int k = 0; k < 3; k++)
                r.m[i][j] += a.m[i][k] * b.m[k][j];
        }
    return r;
}
static Mat inverse(const Mat &p) {
    Mat r{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            r.m[i][j] = p.m[j][i];
            r.m[i][3] -= p.m[j][i] * p.m[j][3];
        }
    return r;
}
constexpr int resolution = 256;
constexpr float width = .064f;
using Texels = std::array<unsigned char, resolution * resolution * 4>;
static Texels pixels{};
static volatile std::sig_atomic_t stop_request = 0;
static void handle_stop(int) { stop_request = 1; }
static void paint() {
    // The orange marker radius is 12 mm. Leave an open center of radius 16 mm.
    for (int y = 0; y < resolution; y++)
        for (int x = 0; x < resolution; x++) {
            int sums[4] = {};
            for (int v = 0; v < 4; v++)
                for (int u = 0; u < 4; u++) {
                    const double a =
                        std::abs((x + (u + .5) / 4. - resolution * .5) * width * 1000 / resolution);
                    const double b =
                        std::abs((y + (v + .5) / 4. - resolution * .5) * width * 1000 / resolution);
                    const double r = std::hypot(a, b);
                    const double minor = std::min(a, b);
                    if (r < 16 || (r > 25 && (minor > 2.6 || r > 31)))
                        continue;
                    bool neon = (r >= 17.5 && r <= 23.5) || (r >= 21 && minor <= 1.5 && r <= 29.8);
                    sums[0] += neon ? 45 : 3;
                    sums[1] += neon ? 255 : 24;
                    sums[2] += neon ? 75 : 15;
                    sums[3]++;
                }
            auto p = &pixels[(y * resolution + x) * 4];
            if (sums[3] > 0) {
                for (int i = 0; i < 3; i++)
                    p[i] = sums[i] / sums[3];
                p[3] = (255 * sums[3] + 8) / 16;
            }
        }
}
static Mat billboard(const Mat &controller, const Mat &head, const Mat &grip) {
    Mat m = mul(inverse(controller), head);
    for (int i = 0; i < 3; i++)
        m.m[i][3] = grip.m[i][3];
    return m;
}
static float separation(const Mat &a, const Mat &b) {
    float d = 0;
    for (int i = 0; i < 3; i++) {
        float v = a.m[i][3] - b.m[i][3];
        d += v * v;
    }
    return std::sqrt(d);
}
static int selftest() {
    int solid = 0;
    for (int i = 0; i < resolution * resolution; i++) {
        auto p = pixels.data() + i * 4;
        auto q = pixels.data() + (resolution * resolution - 1 - i) * 4;
        if (std::memcmp(p, q, 4))
            return 1;
        if (p[1] > 200 && p[3])
            solid++;
        if (std::hypot(i % resolution - 127.5, i / resolution - 127.5) < 60 && p[3])
            return 2;
    }
    if (solid < 5000)
        return 3;
    float worst = 0;
    for (int side : {-1, 1})
        for (int a = -180; a < 180; a += 5)
            for (int b = -180; b < 180; b += 10) {
                const float u = a * .01745329f, v = b * .01745329f;
                Mat head = {{{std::cos(u), 0, std::sin(u), 1},
                             {0, 1, 0, 1.3f},
                             {-std::sin(u), 0, std::cos(u), .28f}}};
                Mat ctrl = {{{1, 0, 0, .4f * side},
                             {0, std::cos(v), -std::sin(v), 1.f},
                             {0, std::sin(v), std::cos(v), -.9f}}};
                Mat local = {
                    {{1, 0, 0, .003117f * side}, {0, 1, 0, -.004277f}, {0, 0, 1, .099501f}}};
                const auto m = mul(ctrl, billboard(ctrl, head, local));
                worst = std::max(worst, separation(m, mul(ctrl, local)));
                for (int i = 0; i < 3; i++)
                    for (int j = 0; j < 3; j++)
                        if (std::abs(m.m[i][j] - head.m[i][j]) > 1e-5f)
                            return 4;
            }
    if (worst > .000001f)
        return 5;
    printf("PASS 5184 grip cases. Maximum center error %.6f mm. Clear center, symmetric ring.\n",
           worst * 1000);
    return 0;
}

struct Ring {
    vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;
    vr::TrackedDeviceIndex_t device = vr::k_unTrackedDeviceIndexInvalid;
    Mat grip{};

    bool create(vr::IVROverlay *overlays, int side) {
        const auto key = side ? "gridroom.repro.right" : "gridroom.repro.left";
        if (overlays->CreateOverlay(key, key, &handle))
            return false;
        return !overlays->SetOverlayInputMethod(handle, vr::VROverlayInputMethod_None) &&
               !overlays->SetOverlayWidthInMeters(handle, width) &&
               !overlays->SetOverlayRaw(handle, pixels.data(), resolution, resolution, 4);
    }

    void resolve(vr::IVRSystem *system, int side) {
        device = vr::k_unTrackedDeviceIndexInvalid;
        const auto role =
            side ? vr::TrackedControllerRole_RightHand : vr::TrackedControllerRole_LeftHand;
        const auto index = system->GetTrackedDeviceIndexForControllerRole(role);
        if (index >= vr::k_unMaxTrackedDeviceCount || !system->IsTrackedDeviceConnected(index))
            return;

        char model[256]{};
        auto length = system->GetStringTrackedDeviceProperty(index, vr::Prop_RenderModelName_String,
                                                             model, sizeof(model));
        if (!length || length > sizeof(model))
            return;
        vr::RenderModel_ControllerMode_State_t mode{};
        vr::RenderModel_ComponentState_t component{};
        vr::VRControllerState_t buttons{};
        auto *models = vr::VRRenderModels();
        // Skip unavailable grip components. Guessing a grip offset would bias the comparison.
        if (models &&
            models->GetComponentState(model, "openxr_grip", &buttons, &mode, &component)) {
            grip = component.mTrackingToComponentLocal;
            device = index;
        }
    }

    void follow(vr::IVROverlay *overlays, const vr::TrackedDevicePose_t *poses) {
        const auto &hmd = poses[vr::k_unTrackedDeviceIndex_Hmd];
        if (!hmd.bPoseIsValid || device >= vr::k_unMaxTrackedDeviceCount ||
            !poses[device].bDeviceIsConnected || !poses[device].bPoseIsValid) {
            overlays->HideOverlay(handle);
            return;
        }
        const Mat local =
            billboard(poses[device].mDeviceToAbsoluteTracking, hmd.mDeviceToAbsoluteTracking, grip);
        if (overlays->SetOverlayTransformTrackedDeviceRelative(handle, device, &local))
            overlays->HideOverlay(handle);
        else
            overlays->ShowOverlay(handle);
    }
};

int main(int argc, char **argv) {
    paint();
    if (argc == 2 && !std::strcmp(argv[1], "--test"))
        return selftest();
    if (argc != 1)
        return 2;
    std::signal(SIGINT, handle_stop);
    std::signal(SIGTERM, handle_stop);
    vr::EVRInitError error = vr::VRInitError_None;
    auto *system = vr::VR_Init(&error, vr::VRApplication_Overlay);
    if (!system || error != vr::VRInitError_None) {
        std::fprintf(stderr, "%s\n", vr::VR_GetVRInitErrorAsEnglishDescription(error));
        return 1;
    }
    auto *overlays = vr::VROverlay();
    Ring rings[2];
    bool ready = overlays && rings[0].create(overlays, 0) && rings[1].create(overlays, 1);
    if (!ready)
        std::fprintf(stderr, "Could not create the SteamVR overlays.\n");
    const auto expires = steady_clock::now() + minutes(10);
    auto next_lookup = steady_clock::now();
    bool quit = false;
    while (ready && !stop_request && !quit && steady_clock::now() < expires) {
        vr::VREvent_t event{};
        while (system->PollNextEvent(&event, sizeof(event))) {
            if (event.eventType == vr::VREvent_Quit)
                quit = true;
        }
        if (quit)
            break;
        if (steady_clock::now() >= next_lookup) {
            for (int i = 0; i < 2; ++i)
                rings[i].resolve(system, i);
            next_lookup = steady_clock::now() + seconds(1);
        }
        vr::TrackedDevicePose_t poses[vr::k_unMaxTrackedDeviceCount]{};
        system->GetDeviceToAbsoluteTrackingPose(vr::TrackingUniverseStanding, 0, poses,
                                                vr::k_unMaxTrackedDeviceCount);
        for (auto &ring : rings)
            ring.follow(overlays, poses);
        std::this_thread::sleep_for(milliseconds(22));
    }
    for (auto &ring : rings) {
        if (ring.handle != vr::k_ulOverlayHandleInvalid)
            overlays->DestroyOverlay(ring.handle);
    }
    if (quit)
        system->AcknowledgeQuit_Exiting();
    vr::VR_Shutdown();
    return ready ? 0 : 1;
}
