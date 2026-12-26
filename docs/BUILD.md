# Build AetherDesk · 构建以太桌面

Use a short, writable checkout path on Windows x64. Scripts assume the layout in this repository. All commands below run in PowerShell 7 at the repository root. A local developer build uses its own signing identity.

## Prerequisites / 环境

- Visual Studio 2022 or Build Tools with Desktop development with C++, the x64 MSVC compiler and Windows SDK. The build locates the tools through vswhere.
- PowerShell 7, .NET Framework 4.8 and JDK 17 with `javac`, `jar` and `java` on PATH or a valid `JAVA_HOME`.
- For the Android text helper, Android Platform 32 r1 and R8 8.7.18. Read the [SDK terms](https://developer.android.com/studio#terms) before deciding whether to download them. The [helper instructions](../work/vr/adbtext/BUILD.md) list pinned inputs and offline options.
- A headset is optional for the offline build and tests. Windows desktop and D3D11 WARP support are needed by the renderer tests.

使用 Windows x64、PowerShell 7、Visual Studio 2022 C++ 桌面开发工具与 Windows SDK、.NET Framework 4.8 和 JDK 17。建议选择可写且较短的项目路径。离线测试使用 D3D11 软件渲染，无需启动头显。

## Local build / 本地构建

Only run the first command if you accept the Android SDK license. With existing licensed JARs use `.\scripts\AndroidSdk.ps1 -Offline` instead. SDK files never enter a release.

以下第一条命令仅供阅读并接受 Android SDK 条款后使用。已有相应授权的本地文件时，可以改用 `-Offline` 校验。

```powershell
.\scripts\AndroidSdk.ps1 -AcceptAndroidSdkLicense
.\scripts\Build.ps1 -Runtime -Test
.\outputs\AetherHub.exe
```

Build downloads pinned OpenXR and FFmpeg inputs, creates a DPAPI-protected local module key, compiles the Windows host and helpers, builds both Java tools, verifies the feature DLL and publishes three native plugins. `-Runtime` adds Android streaming dependencies to the local installation. `-Test` runs the offline suite. Without `-Runtime`, install those tools from the hub when needed. `-Offline` uses already restored SDK inputs. Combining `-Offline` with `-Runtime` still permits runtime downloads.

构建会获取已锁定摘要的 OpenXR 和 FFmpeg 依赖，并用 Windows DPAPI 保护本机模块密钥。构建结果在 `outputs`。`-Runtime` 准备安卓运行组件，`-Test` 跑离线测试，`-Offline` 复用已还原的 SDK。需要完全离线时请勿同时指定 `-Runtime`。

```powershell
.\scripts\Test.ps1
.\scripts\Package.ps1
```

The test suite uses synthetic input, fake Android devices, D3D11 WARP and temporary signed test modules. Its mobile video test is skipped if there are no video libraries in the build and `AETHERDESK_TEST_FFMPEG` is unset. The packaging script selects a fixed list of files into a new staging folder, verifies the signed module, builds a ZIP and a per-user setup EXE, then unpacks that EXE and compares each file by SHA-256. The files to distribute are in `dist`. Never distribute your live `outputs` or `work/vr/hot/keys` folders.

测试使用合成输入、模拟安卓设备和临时签名模块。缺少视频运行库且未设置 `AETHERDESK_TEST_FFMPEG` 时，跳过手机视频模拟。打包脚本按清单取文件，校验模块，生成安装程序、便携包和校验文件，再实际解压安装程序逐文件比对。只发布 `dist` 的成品。不要分发你的运行目录或签名密钥。

## Hot updates / 热更新

- To publish a compatible change to UI, input or scene code, run `.\work\vr\compile.cmd hot`. The validator pinned at the full host build checks the update before the version pointer changes. Release any held controls to let the swap complete.
- For independent modules see [the mod guide](PLUGINS.md). For API layout, device transport, thread ownership or OpenXR lifecycle changes, rebuild and restart the host.
- Run `.\scripts\Build.ps1` when changing the host. Keep `work/vr/hot/keys` local. A different PC or Windows user should use its own source checkout and sign its own binaries.

界面、输入和场景代码在接口兼容时可用 `.\work\vr\compile.cmd hot` 发布。独立功能见[插件指南](PLUGINS.md)。改动设备传输、跨模块数据结构或 OpenXR 生命周期时需要重建并重启主程序。模块签名校验与 Windows Authenticode 程序签名是两套机制，当前安装包未使用 Windows 发行者证书签名。
