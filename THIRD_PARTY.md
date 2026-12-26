# Third-party components · 第三方组件

AetherDesk's [project license](LICENSE) covers its own work. The following components and data retain their upstream licenses. Keep the original notices when redistributing them.

第三方程序、数据和 SDK 各自遵循上游授权。发布目录只预置运行 OpenXR 所需的加载器和键盘词库等文件。安装手机与头显视频功能时，脚本会从上游下载所需的 Android 工具，先核对 SHA-256，再提取列出的文件。请保留随附的许可和来源说明。

## Included with the desktop · 随桌面提供

| Component | Origin and notices |
| --- | --- |
| OpenXR loader 1.1.65, Windows x64 | Copyright © 2017–2026 The Khronos Group Inc. The unmodified loader comes from the [official SDK release](https://github.com/KhronosGroup/OpenXR-SDK-Source/releases/tag/release-1.1.65). Its [Apache 2.0 license](https://github.com/KhronosGroup/OpenXR-SDK-Source/blob/release-1.1.65/LICENSE) is installed at `Link工具/VR/OpenXR-LICENSE.txt`. The build also uses the SDK headers and import library. |
| Offline Pinyin dictionary | [pypinyin 0.56.0](https://pypi.org/project/pypinyin/0.56.0/), [pinyin-data](https://github.com/mozillazg/pinyin-data), [phrase-pinyin-data](https://github.com/mozillazg/phrase-pinyin-data) and [jieba 0.42.1](https://pypi.org/project/jieba/0.42.1/) supply MIT-licensed pronunciations and word frequencies. The build normalizes readings, filters entries, and ranks candidates. See the [dictionary notices](work/vr/pinyin/THIRD-PARTY-NOTICES.txt) in the source tree or `Link工具/VR/pinyin/THIRD-PARTY-NOTICES.txt` in the installation. |

## Local runtime downloads · 安装时获取

The [dependency script](scripts/Dependencies.ps1) checks file hashes on both fresh downloads and cached archives. The Windows packages come from Genymobile's official scrcpy releases. AetherDesk uses the Android servers directly and never starts the scrcpy desktop client.

| Component | Version and use | License and source |
| --- | --- | --- |
| scrcpy Android server | [2.7](https://github.com/Genymobile/scrcpy/releases/tag/v2.7) for the Quest auxiliary display and [5.2](https://github.com/Genymobile/scrcpy/releases/tag/v5.2) for a separately authorized phone. The protocols differ. | Apache 2.0. Copyright © 2018 Genymobile and © 2018–2026 Romain Vimont. The installed `licenses` folder contains the notices for [2.7](licenses/scrcpy-2.7.txt) and [5.2](https://github.com/Genymobile/scrcpy/blob/v5.2/LICENSE). |
| FFmpeg | Both video paths dynamically load the unmodified 7.0.2 shared libraries from scrcpy 2.7. `avcodec-61.dll`, `avutil-59.dll` and `swresample-5.dll` reside in `Link工具/辅助屏`. | [LGPL 2.1 or later](licenses/FFmpeg-LGPL-2.1.txt) · [FFmpeg 7.0.2 source](https://ffmpeg.org/releases/ffmpeg-7.0.2.tar.xz) · [Upstream build recipe](https://github.com/Genymobile/scrcpy/blob/v2.7/app/deps/ffmpeg.sh) · [License information](https://ffmpeg.org/legal.html). Use ABI-compatible replacements in that directory. |
| Android Debug Bridge | ADB 37.0.4 and its two Windows support DLLs from the scrcpy 5.2 Windows package go into `tools`. An absolute `AETHERDESK_ADB` override selects an existing installation. | [Upstream Windows package recipe](https://github.com/Genymobile/scrcpy/blob/v5.2/app/deps/adb_windows.sh) · [Android SDK Platform-Tools and terms](https://developer.android.com/tools/releases/platform-tools) · [ADB source](https://android.googlesource.com/platform/packages/modules/adb/). |

For a fresh project build, the script selects headers from the [FFmpeg 7.0 source archive](https://ffmpeg.org/releases/ffmpeg-7.0.tar.xz), rewrites include prefixes to relative paths and generates the two x64 platform constants in `avconfig.h`. The original LGPL text remains in the local include tree. The software uses replaceable FFmpeg DLLs under the LGPL. Rights under that license include modifying those libraries and reverse engineering for debugging such modifications.

两个 scrcpy 服务分别适配头显辅助屏和无线手机。二者共用 FFmpeg 7.0.2 动态库。用户可替换兼容的动态库，并依据 LGPL 修改和调试这些库。Windows 使用的 ADB 来自 scrcpy 上游安装包，用户也可以在环境变量 `AETHERDESK_ADB` 中提供已有 adb.exe 的绝对路径。

## External software and services · 其他环境与服务

- Windows supplies the native graphics, capture, .NET Framework and desktop APIs. The Windows x64 build uses Microsoft Visual C++. See [Microsoft's runtime download page](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). The Meta Quest Link runtime is installed separately.
- The Android text helper uses Android SDK platform 32 and Google's D8 compiler from R8 at build time. See the [Android SDK terms](https://developer.android.com/studio#terms) and [R8 project](https://r8.googlesource.com/r8/). The helper contains AetherDesk's compiled Java code.
- The store helper runs with Java 17. Its catalog and app downloads come from [F-Droid's repository](https://f-droid.org/en/docs/All_our_APIs/) or mirrors. Each app keeps its own license. AetherDesk ships no third-party APK or prefilled catalog.

Meta Quest Link、微软运行库和 Java 等软件有各自的安装及使用条款。F-Droid 应用在用户选择后单独下载，使用前请查看应用详情中的许可证。项目与上述厂商或组织均无隶属关系。

## Reproducible installation · 可重复安装

From the repository root, use Windows PowerShell 5.1 or PowerShell 7. The command accepts a destination containing spaces.

```powershell
.\scripts\Dependencies.ps1 -Build
.\scripts\Dependencies.ps1 -Runtime -Destination '.\outputs'
```

For an installed copy, run the second command from the installation directory with `-Destination .`. The `-LoaderOnly` packaging option installs the OpenXR loader and notices. It leaves Android dependencies for local installation.

The default archive cache is `%LOCALAPPDATA%\AetherDesk\Cache\dependencies`. To work offline, put the matching archives in a folder and pass its path with `-Cache`. The script checks the SHA-256 digests pinned in its source and extracts only named files.

| Download | Required by |
| --- | --- |
| [openxr_loader_windows-1.1.65.zip](https://github.com/KhronosGroup/OpenXR-SDK-Source/releases/download/release-1.1.65/openxr_loader_windows-1.1.65.zip) | Build or missing loader |
| [ffmpeg-7.0.tar.xz](https://ffmpeg.org/releases/ffmpeg-7.0.tar.xz) | Build |
| [scrcpy-win64-v2.7.zip](https://github.com/Genymobile/scrcpy/releases/download/v2.7/scrcpy-win64-v2.7.zip) | Local runtime |
| [scrcpy-win64-v5.2.zip](https://github.com/Genymobile/scrcpy/releases/download/v5.2/scrcpy-win64-v5.2.zip) | Local runtime |

已安装版可在安装目录运行 `.\scripts\Dependencies.ps1 -Runtime -Destination .` 修复视频依赖。离线安装时，可把上表所需的压缩包放入同一目录，用 `-Cache` 指定其路径。脚本会检查缓存文件和下载文件的 SHA-256。
