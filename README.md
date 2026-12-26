<p align="center"><img src="art/mark.png" width="88" alt="AetherDesk"></p>
<h1 align="center">AetherDesk · 以太桌面</h1>
<p align="center">One VR workspace for Windows, Quest apps and your Android phone.</p>
<p align="center"><a href="README.zh-CN.md">简体中文</a> · <a href="https://github.com/yanyvpingsheng/AetherDesk/releases/latest">Download for Windows x64</a> · <a href="docs/USAGE.md">Controls</a> · <a href="docs/PLUGINS.md">Make a mod</a> · <a href="LICENSE">MITNC-1.1</a></p>

Place each monitor where you want it. Keep a Quest app beside your editor, answer a message on your phone with a controller, then turn your wrist to tilt a display. AetherDesk is a standalone Windows OpenXR application for wired Meta Quest Link. It uses a shared 3D depth buffer for all panels.

[![Farmyard, Sky Loft, Poolside, Aurora, Atelier, Station, Sky Mill and Whales](docs/images/worlds.jpg)](docs/SCENES.md)

*Eight new places, rendered offline by AetherDesk. Open Scene in VR and choose Living or Anime. The four original environments are under Classic.*

## First run

1. Install Meta Quest Link and the [Microsoft Visual C++ x64 runtime](https://aka.ms/vs/17/release/vc_redist.x64.exe) on Windows 10/11 x64. Connect one Quest by USB and enter wired Link.
2. Get the **setup EXE** or the **portable ZIP** from [Releases](https://github.com/yanyvpingsheng/AetherDesk/releases/latest). Run the installer or fully extract the ZIP and open `AetherHub.exe`. Choose English or 简体中文.
3. Select **Set up tools** on the Overview page for Android tools. The hub verifies upstream downloads against pinned SHA-256 values. Enable developer mode and authorize USB debugging on the headset for Quest app features. F-Droid needs [Java 17+](https://adoptium.net/temurin/releases/?version=17).
4. Choose **Start VR desktop**. Close the Link overlay with the Meta button. Point and pull the trigger to click. Hold the side grip to move or rotate a panel. With grip held, use the stick for distance and size.

**Release status** · v0.1.4 is an early Windows x64 release developed on Quest 2. Browse all 12 environments with previews in the hub’s [Scene switcher](docs/DESKTOP-MODS.md). Compatibility with other headsets is unconfirmed.

## Automatic updates

The installed and portable editions check GitHub Releases at launch and hourly during use. Compatibility and signature checks run before publishing live feature modules, bundled plugins and unmodified stock art. Finish dragging or taking a screenshot and release the controllers to let the desktop switch code. Changes to the host wait until the affected apps exit. The updater never forces a restart or disconnects Link.

Select **Updates** on the left of the VR toolbar to check for a release, read its notes and follow the download in MiB and percent. In the hub, use **Updates & tools** to turn off automatic checks or select **Check now**. To upgrade 0.1.0 once, place [AetherUpdate.exe](https://github.com/yanyvpingsheng/AetherDesk/releases/latest/download/AetherUpdate.exe) beside the original AetherDesk.exe and double-click it. See [updates and local data](docs/USAGE.md#updates).

## Inside the workspace

![English toolbar rendered with simulated inputs](docs/images/toolbar.png)

| Panel | What you can do |
| --- | --- |
| Windows | Position up to six extended displays independently. Point at a panel to move the real Windows cursor. |
| Quest apps | Launch a 2D Android app on a separate display, browse F-Droid, install a trusted APK and type Chinese with Pinyin. Switching can close the previous app. |
| Android phone | Pair via QR code on your LAN. The PC can use Ethernet. A separate panel supports taps, swipes, scrolling and rotation. |
| Tools | Capture one panel or a timed left-eye view. Check headset and controller battery levels and estimated net battery power. |
| Desktop hub | Browse screenshots, locate files in Explorer, pair a phone and manage custom pages. |
| Scenes | Choose from [12 Classic, Living and Anime scenes](docs/SCENES.md), including a courtyard, poolside hotel and aquarium. Adjust the sky and weather. Replace a static OBJ, vary fog and reflections, or apply a texture pack. |
| Mods | Enable a clock, focus timer or fireflies. Load a text preset or build a signed native module without restarting the desktop. |

[Controls, privacy and troubleshooting](docs/USAGE.md) · [Scene and material formats](docs/SCENES.md) · [Plugin API and examples](docs/PLUGINS.md) · [Build and test](docs/BUILD.md)

## Contributing

A good first mod is a scene preset. Copy [the evening example](examples/evening) into `插件` in the install folder and choose **Mods → Apply**. For code changes, build a local host with its own signing key. See [CONTRIBUTING.md](CONTRIBUTING.md) before sharing patches or diagnostics.

## Terms

AetherDesk is **source-available** under the [MIT + No Capture License 1.1](LICENSE). Its eligibility restrictions fall outside the OSI Open Source Definition. Third-party software and data keep [their own terms](THIRD_PARTY.md). Android streaming uses dynamically loaded [FFmpeg](https://ffmpeg.org/) under [LGPL 2.1 or later](licenses/FFmpeg-LGPL-2.1.txt) · [Source](https://ffmpeg.org/releases/ffmpeg-7.0.2.tar.xz). AetherDesk is an independent project with no affiliation to Meta, Google or the upstream projects.
