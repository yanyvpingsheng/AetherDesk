<p align="center"><img src="art/mark.png" width="88" alt="以太桌面"></p>
<h1 align="center">AetherDesk · 以太桌面</h1>
<p align="center">把电脑、头显应用和手机，摆进同一个 VR 空间。</p>
<p align="center"><a href="README.md">English</a> · <a href="https://github.com/yanyvpingsheng/AetherDesk/releases/latest">下载 Windows 版</a> · <a href="docs/USAGE.md">手柄操作</a> · <a href="docs/PLUGINS.md">插件开发</a> · <a href="LICENSE">MITNC-1.1</a></p>

主屏写代码，副屏查资料，旁边放一块手机屏。握住任何一块屏幕，转动手腕调整角度，松手后桌面就会记住位置。以太桌面是一个独立的 Windows OpenXR 应用，面向有线 Meta Quest Link。各屏幕共享场景深度，重叠时能正确遮挡。

[![农家小院、云端大平层、酒店泳池、极光木屋、魔法画室、晴海车站、风车浮岛和鲸海水族馆](docs/images/worlds.jpg)](docs/SCENES.md)

*上图是以太桌面离线渲染的八个新环境。打开 VR 工具栏的「场景」，选择「生活空间」或「二次元」。原来的四景都在「经典场景」里。*

## 第一次使用

1. 准备 Windows 10/11 x64、Meta Quest Link 和 [Visual C++ x64 运行库](https://aka.ms/vs/17/release/vc_redist.x64.exe)。用 USB 连接一台 Quest，进入有线 Link。
2. 在 [Releases](https://github.com/yanyvpingsheng/AetherDesk/releases/latest) 下载安装程序，或将便携 ZIP 完整解压到可写目录。打开 `AetherHub.exe`，可切换简体中文和英文。
3. 在「总览」点「安装组件」。启动器从上游获取安卓工具并校验 SHA-256。头显应用功能需要开启开发者模式并允许本机 USB 调试。使用 F-Droid 目录还需要 [Java 17 或更高版本](https://adoptium.net/temurin/releases/?version=17)。
4. 点「进入 VR 桌面」。如果 Link 菜单遮住桌面，按一次 Meta 键。扳机点按，侧握把移动和旋转屏幕，握住时拨摇杆可调远近和大小。

**版本说明** · v0.1.4 适用于 Windows x64，主要在 Quest 2 上开发。电脑端可在[场景切换器](docs/DESKTOP-MODS.md)里预览和切换全部 12 个场景。其他头显型号的兼容性尚未确认。

## 自动更新

安装版和便携版会在打开启动器或 VR 桌面时检查 GitHub 正式版，运行期间每小时再检查一次。签名与内容校验通过后，兼容的功能模块、内置插件和未改动的默认场景素材会直接更新。按住扳机或拖动屏幕时会等你松手。需要替换的主程序会等相关应用自然退出，更新器不会中断 Link 或强制重启。

在 VR 工具栏左侧点「更新」，可以手动检查、查看当前版本、翻阅更新说明，并查看下载百分比和已下载大小。在启动器「更新与工具」页面可以关掉自动检查，或点「立即检查」。从 0.1.0 升级时，把 [AetherUpdate.exe](https://github.com/yanyvpingsheng/AetherDesk/releases/latest/download/AetherUpdate.exe) 放在原版 AetherDesk.exe 旁，双击并确认一次。详见[更新与数据保留](docs/USAGE.md#updates)。

## 可以做什么

| 模块 | 功能 |
| --- | --- |
| 多屏桌面 | 最多摆放六块 Windows 扩展显示器，手柄可操作电脑真实鼠标。 |
| 头显应用 | 直接显示安卓应用，支持本地 APK 安装、F-Droid 商店和拼音键盘。切换时可能退出上一个应用。 |
| 手机投屏 | 局域网扫码配对，电脑可以接网线。手机独立成屏，支持点按、滑动、滚动和横竖屏。 |
| 日常工具 | 单屏截图、倒计时视野截图、头显和手柄电量、估算电池净功率。 |
| 电脑端 | 在截图相册中浏览原图或定位文件，在「安卓手机」配对，在「桌面插件」管理自定义页面。 |
| 场景 | [经典场景、生活空间和二次元](docs/SCENES.md)共十二景，包括农家小院、酒店泳池和鲸海水族馆。支持天空、雨雪、光影包和静态 OBJ 模型。 |
| 插件 | 自带时钟、专注计时和萤火虫。可热加载场景预设及本机编译签名的原生模块。 |

尝试第一个 MOD 时，把 [evening 文件夹](examples/evening) 整个复制到安装目录的 `插件` 中，打开「插件」并对「晚霞小岛」点「应用」。修改原生代码需先构建一份带自己签名密钥的桌面。

[使用与排错](docs/USAGE.md) · [场景与光影包](docs/SCENES.md) · [插件接口与示例](docs/PLUGINS.md) · [构建与测试](docs/BUILD.md) · [参与开发](CONTRIBUTING.md)

## 许可

以太桌面按 [MIT + No Capture 1.1](LICENSE) 公开源码。协议对授权对象有限制，因此项目归类为 source-available，不符合 OSI 的开源定义。第三方组件遵循[各自的许可](THIRD_PARTY.md)。安卓投屏动态加载 [FFmpeg](https://ffmpeg.org/)，适用 [LGPL 2.1 或更新版本](licenses/FFmpeg-LGPL-2.1.txt)，可获取[对应源码](https://ffmpeg.org/releases/ffmpeg-7.0.2.tar.xz)。本项目独立开发，与 Meta、Google 及上游项目均无隶属关系。
