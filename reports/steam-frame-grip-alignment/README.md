# Steam Frame shows displaced controller grips in native Godot XR

**With foveation and subsampled images enabled**, the orange grip markers in Grid Room appeared above and to the left of SteamVR’s green reference rings. The gap changed with head angle even when the controller rested on a stationary surface. After disabling foveation, subsampled images and viewport variable rate shading (VRS) together, the rings surrounded the dots in the headset.

This is evidence for [Godot issue #124520](https://github.com/godotengine/godot/issues/124520). The same apparent hand displacement also appeared in the XR Tools demo. The measurements and screenshots below come from the full Grid Room application. The [small Grid Room project](grid-room/) isolates the grip markers for follow-up tests.

[Download the Grid Room reproduction project and optional ring source](https://github.com/rendall/godot-xr-tools/raw/refs/heads/reports/steam-frame-grip-alignment/reports/steam-frame-grip-alignment/grid-room-grip-test.zip)

## Expected and observed behavior

The orange dot should stay centered in the green ring as the viewer turns or changes reach. Both mark the same controller grip. Godot draws the dot directly on the controller node, independent of the glove mesh. A temporary OpenVR overlay draws the green ring at SteamVR’s `openxr_grip` component for that controller. Both screenshots were taken with the Steam dashboard closed.

![With foveation enabled, both orange dots are above and left of the green SteamVR rings.](screenshots/frame-grips-on.jpg)

![The distant controller is stationary. Its orange dot is above and to the left of the separate green ring.](screenshots/frame-distant-on.jpg)

These are unmodified 1920 × 1080 Steam screenshots. Approximate center differences in the first image are 31 pixels left and 26 up for the left controller, and 69 left and 33 up for the right. The distant marker in the second image is 36 pixels left and 35 up. These pixel measurements apply to the screenshots only.

## Test environment

| Component | Tested configuration |
| --- | --- |
| Hardware | Steam Frame and its paired Frame controllers, running the game locally on ARM64 |
| OS | SteamOS 0.5.11, build 20261201.6121205 |
| Engine | Godot 4.7.2 stable official, `ed1daf0bf`, Linux ARM64 release export |
| Graphics | Vulkan 1.4.363, Mobile renderer, Turnip Adreno 750, 1728 × 1728 per eye, 144 Hz |
| Runtime | SteamVR/OpenXR 2.19.5, OpenXR 1.0 |
| Project | Grid Room with Godot XR Tools 4.6.0 and local changes |
| Tracking | Native Valve Frame interaction profile, both controllers using `grip`, world scale 1.0, custom hand offsets zero |

## Reproduce with the reduced Grid Room project

1. Open [grid-room/project.godot](grid-room/project.godot) in Godot 4.7.2. The scene uses a plain room and one orange sphere at each controller’s grip origin. It has no add-on dependencies. The blue gloves in the original screenshots are omitted.
2. Install matching export templates and use the included **Linux** preset for ARM64. Copy both `grid-room-test` and `grid-room-test.pck` into one directory on Steam Frame. Run the executable locally through Steam with `--xr-mode on` and both controllers awake.
3. Press the Steam button to compare each orange dot with the grip of SteamVR’s controller model. Rest a controller on a stable surface within view. Turn your head slightly and pause. Compare the separation near the center and near either edge of the view. For precise reference rings with the dashboard closed, use the optional helper below.
4. Close the app. In [project.godot](grid-room/project.godot), change only `openxr/foveation_with_subsampled_images` to `false` under `[xr]`. Export again, replace both files and repeat from the same viewing positions. Keep the foveation level at High. This tests [Bastiaan Olij’s proposed workaround](https://github.com/godotengine/godot/issues/124520#issuecomment-6204745412).
5. To repeat the broader change that restored alignment in the original run, start from the previous step, set the level to 0 and dynamic foveation to false, then replace `Viewport.VRS_XR` with `Viewport.VRS_DISABLED` in [room.gd](grid-room/room.gd). Export again and restart.

| Setting | Original | Subsampled images off only | Combined change |
| --- | --- | --- | --- |
| `xr/openxr/foveation_level` | 3 (High) | 3 (High) | 0 (Off) |
| `xr/openxr/foveation_dynamic` | true | true | false |
| `xr/openxr/foveation_with_subsampled_images` | true | false | false |
| `xr/openxr/foveation_eye_tracked` | true | true | true |
| `xr/openxr/extensions/eye_gaze_interaction` | false | false | false |
| XR viewport `vrs_mode` | `VRS_XR` | `VRS_XR` | `VRS_DISABLED` |
| Full Grid Room headset observation | Markers displaced | Untested | Aligned visually |

The original export used the defaults for some of these settings. They describe the configuration requested by the application. Actual driver behavior can differ. The full Grid Room test disabled VRS after XR Tools startup and verified the resulting viewport mode. The reduced project was exported for ARM64 in all three configurations and checked headlessly. Its visual result still needs verification on a headset.

## Tracking measurements and limits

In a separate stationary capture with the dashboard open and the discrepancy visible, we paired 198 samples per controller. We compared headset-relative OpenXR grips with OpenVR poses transformed to the corresponding grip component. The root mean square differences were 0.54 mm on the left and 0.32 mm on the right. The calculated positions in each eye agreed to about 0.03% of the eye image size. Those calculations use view and projection matrices before final display composition. The screenshots show the visible result.

Both screenshots show the original configuration. The combined change was checked visually in the headset. We cannot yet isolate one setting or assign the fault to a particular component. The upstream discussion covers [version differences between Godot 4.7.2 and 4.8 beta 1](https://github.com/godotengine/godot/issues/124520#issuecomment-6223946976) and [Steam Frame support for subsampled images at the time](https://github.com/godotengine/godot/issues/124520#issuecomment-6375494122).

## Optional independent SteamVR reference

The [OpenVR helper](reference/rings.cpp) is a standalone version of the overlay used in the original comparison. It asks SteamVR for the render model’s `openxr_grip` component. It keeps the center fixed on that point while turning the ring to face the headset. A missing component or invalid pose hides the ring. Neither the helper nor the Godot scene applies hand calibration.

With a C++17 compiler and the SteamVR headers and library installed at the paths used on our Frame, run these commands from the directory containing `reference/`.

```sh
vr=/opt/steamvr
g++ -std=c++17 -O2 -isystem "$vr/tools/hellovr_vulkan_linux/src/openvr/headers" \
    reference/rings.cpp -L"$vr/bin/linuxarm64" -Wl,-rpath,"$vr/bin/linuxarm64" \
    -lopenvr_api -o rings
./rings --test
./rings
```

The self-test checks the ring image and 5,184 simulated poses without starting SteamVR. Run `./rings` in the same SteamVR session as the game, then close the dashboard for the comparison. The helper exits on Ctrl+C, SteamVR shutdown or after ten minutes.
