# Android text helper · 安卓中文输入助手

AetherDesk compiles `QuestText.java` into `QuestText.jar` for use with Android's `app_process`. The JAR contains the helper's DEX bytecode. The local SDK inputs stay in this directory, outside version control and the packaged app.

## Prepare the build inputs

Use a local JDK 17 with `javac`, `java` and `jar` on PATH, or set `JAVA_HOME`. Review the [Android SDK terms](https://developer.android.com/studio#terms). If you accept them, run the following command from the repository root.

```powershell
.\scripts\AndroidSdk.ps1 -AcceptAndroidSdkLicense
```

The script downloads from Google, checks SHA-256, extracts only the platform API JAR and verifies the resulting files. It leaves other SDK installations alone. Existing files with unexpected hashes are preserved and reported.

| Input | Source | SHA-256 |
| --- | --- | --- |
| SDK platform 32 revision 1 | [platform-32_r01.zip](https://dl.google.com/android/repository/platform-32_r01.zip) | `01D8DA1C900E70FCF5DA39767D5444E39928935B1A5927055CE749FC348CA7AE` |
| `android.jar` | `android-12/android.jar` inside that archive | `173D24A7B972769008D3C789073C21B3BE6A8ECDBF946BACB9EF261B70FDFA54` |
| R8 with [D8](https://developer.android.com/tools/d8) | [r8-8.7.18.jar](https://dl.google.com/dl/android/maven2/com/android/tools/r8/8.7.18/r8-8.7.18.jar) saved as `r8.jar` | `58366F77067207C39A17D469DE7B05701D2877212A9C55201BCB0AF43E59E903` |

If you already have licensed copies, place the two matching JARs in `work/vr/adbtext` and run `.\scripts\AndroidSdk.ps1 -Offline` to verify. Alternatively, place `platform-32_r01.zip` and `r8-8.7.18.jar` in a cache folder and run `.\scripts\AndroidSdk.ps1 -Offline -Cache 'D:\Android build inputs'`. Offline mode never accesses the network. The default cache is `%LOCALAPPDATA%\AetherDesk\Cache\dependencies`.

## Build just the helper

```powershell
Set-Location .\work\vr\adbtext
.\build.cmd QuestText.java QuestText.jar
```

The compiler targets Java 8 class files. D8 uses minimum API 26. Each invocation has a separate temporary build directory and checks that the output contains `classes.dex`. The top-level build also performs these steps.

## 中文说明

构建时需要 JDK 17。请先阅读 [Android SDK 条款](https://developer.android.com/studio#terms)，同意后再从仓库根目录运行 `.\scripts\AndroidSdk.ps1 -AcceptAndroidSdkLicense`。脚本从 Google 下载指定版本，校验压缩包和两个 JAR 文件。若本机已有不同版本，会保留原文件并提示处理。

离线构建可将有权使用的 `android.jar` 和 `r8.jar` 放到 `work/vr/adbtext`，运行 `.\scripts\AndroidSdk.ps1 -Offline` 核验。也可使用 `-Offline -Cache` 指向含有上表两个原始下载文件的目录。发布时只需本项目编译的 `QuestText.jar`，请勿打包 SDK、R8 或下载缓存。
