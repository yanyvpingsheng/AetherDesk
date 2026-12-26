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

## GitHub Releases / 自动更新发布

The release client checks the [latest stable release](https://docs.github.com/en/rest/releases/releases#get-the-latest-release) of `yanyvpingsheng/AetherDesk`. The update channel requires a canonical tag such as `v0.1.3`. A local build starts with automatic checks disabled. Builds made with a different signing key cannot consume official updates.

正式发布的安装版和便携版默认检查更新。本地源码构建默认关闭 GitHub 自动检查。自建版本只信任本地签名，不能接受官方签名的更新。维护发布渠道时，请保管首次构建时使用的签名密钥，禁止提交密钥目录。兼容性变动必须同步递增相应的模块接口版本。

For a full release, update the version in Build.ps1, Setup.cs, Hub.cs and Update.cs, then run the build and packaging commands above. For a hot-only release, start with the exact host and helper binaries of the previous public package, publish only the compatible feature or built-in plugin changes, and use the following example with the next version. Recompiling the host or helpers changes binary hashes and can require an exit for those components.

```powershell
.\work\vr\compile.cmd hot
.\scripts\Package.ps1 -HotVersion 0.1.4
.\scripts\UpdateTest.ps1
.\scripts\LiveUpdateTest.ps1
```

纯热更新沿用上一版的主程序、启动器和助手文件，只重编实际改动的模块。使用 `-HotVersion` 指定更高的版本号，已有用户就能在桌面运行中完成全部更新。常规版本也会先发布兼容模块，剩余文件在相关进程正常退出后自动替换。

Upload the four files named in `dist/SHA256SUMS.txt` and that checksum file to a **draft** release. Verify all five assets before marking it latest. Keep the ZIP name and bytes intact. Its exact digest, size, version and compatibility fingerprint are signed in `AetherDesk-update.txt`. The client also verifies each module signature. Publish a higher version for a correction. Keep the original signing identity across releases.

先创建 GitHub 草稿版本，上传校验表中列出的四个文件及校验表本身，核对后再发布为最新正式版。请勿改名或重压缩 ZIP。更新器会重新核对版本、大小、摘要、兼容性及模块签名。更新文件清单由 `launcher/UpdatePlan.cs` 限定，改变打包结构前需先发布支持新格式的客户端。


## VR update panel / 头显更新面板

The VR panel reads small UTF-8 files beside the app only while open. The worker writes the installed version to `version.txt` and the current state and target version to the first two lines of `.updates/status.txt`. While downloading, the next two lines are bytes received and expected. A two-line status from an older worker has no percentage. `.updates/notes.txt` stores the release version followed by a bounded plain-text summary. A manual check launches the same local updater with `--check`. No HTTP calls run on the render thread.

发布说明请优先使用简短的中文和英文条目。更新面板仅展示 GitHub 正式版正文的纯文本摘要，会过滤链接、代码和下载文件等内容。说明可以独立修改，不参与更新的签名验证或执行。更新器仍然使用签名清单核对版本、大小、兼容性标识和文件摘要。
