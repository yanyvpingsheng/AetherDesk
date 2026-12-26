# AetherDesk · Quick guide / 使用指南

## Start / 启动

Install Meta Quest Link on a Windows 10/11 x64 PC with an OpenXR-capable graphics driver and the Microsoft Visual C++ x64 runtime. Use a data-capable USB cable and one authorized Quest. Select wired Link on the headset. On the PC, run AetherHub.exe, choose your language, prepare the Android tools and start the desktop. Language changes apply when you next open the desktop or phone assistant. Close the Link menu with the Meta button.

在 Windows 10/11 x64 上安装 Meta Quest Link 和微软 Visual C++ x64 运行库，使用支持数据传输的 USB 线接入一台 Quest。头显选择有线 Link，电脑打开 AetherHub.exe，选择语言，安装安卓组件并进入桌面。语言在下次打开桌面或手机助手时生效。若原生菜单挡住视野，按 Meta 键收起。

For Quest app features, enable developer mode and approve this computer for USB debugging on the primary headset account. Multiple authorized headsets are ambiguous. Disconnect extras before starting. App labels default to the last package component. An optional Link工具/VR/labels.txt can supply one label per line, e.g. `- Reader org.example.reader`.

操作头显里的安卓应用需要开发者模式。用头显主账号为这台电脑授权 USB 调试。连接多台头显时请只保留一台。默认应用名取包名最后一段。可在 Link工具/VR/labels.txt 里用 `- 阅读器 org.example.reader` 的格式逐行指定名称。

## Touch controllers / 手柄

| Gesture / 操作 | Result / 效果 |
| --- | --- |
| Trigger / 食指扳机 | Click, hold and drag or swipe. 点击，按住可拖动或滑动。 |
| Stick / 摇杆 | Scroll over a screen. 指向屏幕上下拨动可滚动。 |
| Grip / 侧握把 | Move the panel and rotate your wrist. 抓住屏幕后可移动和旋转。 |
| Grip + stick / 握把与摇杆 | Vertical changes distance. Horizontal changes size. 上下调远近，左右调大小。 |
| A or X | Right-click on Windows. 电脑右键。 |
| B or Y | Close a menu or cancel a capture. Otherwise tap to recenter, hold about 1.5 s to reset. 关闭菜单或取消截图。平时短按回正，长按约 1.5 秒重置布局。 |

The nearest panel gets the pointer. To reach a panel behind it, grab an exposed edge. Windows panels move the real mouse. Start with ordinary user permissions. Windows can block input to elevated apps. Close those apps or run them normally if possible.

射线优先命中近处的屏幕。需要挪动后面的屏幕时抓它露出来的边缘。电脑屏会操作真实鼠标。建议先使用普通权限启动。Windows 可能限制对管理员窗口的输入，优先考虑让目标应用以普通权限运行。

## Android phone / 手机

Connect an Android 11+ phone and the PC to the same trusted LAN. Ethernet for the PC and Wi-Fi for the phone work together. Open Connect phone. On the phone, open Developer options → Wireless debugging → Pair device with QR code. Scan the PC code and verify the identity in the confirmation dialog. A local six-digit code is also supported. Keep codes private. The pairing and connection ports differ. If the second service is missing, toggle wireless debugging off and back on. Guest Wi-Fi and client isolation may prevent discovery.

安卓 11 及以上手机和电脑连入同一可信局域网。电脑可接网线。打开「连接安卓手机」，在手机「开发者选项 → 无线调试 → 使用二维码配对设备」扫描电脑上的码。核对设备后确认投屏，也可在本机输入临时六位码。配对与连接使用不同端口，配对成功却没有设备时，可关掉再打开无线调试。访客网络或设备隔离可能阻碍自动发现。

Look to your right, about 70° from center in the default layout. The phone panel follows orientation. It sends touch events, without audio or clipboard sync. Close the assistant to keep the selection. Stop casting to forget the selection. To revoke the PC's debugging access, forget it on the phone too. Some protected screens may appear blank.

手机屏初始在正前方偏右约 70°，跟随手机横竖屏。支持触控，不同步声音或剪贴板。关闭助手会保留投屏目标，「停止投屏」可清除选择。要撤销电脑调试授权，还需在手机上忘记这台电脑。受保护的画面可能显示为空白。

## Quest apps, capture and power / 应用、截图和供电

- Save your work first. Switching can close the previous app started by AetherDesk and interrupt its downloads. Use Exit app to release the auxiliary display before leaving. 切换可能结束本工具启动的上一个应用并中断下载。先保存进度，想释放辅助屏可先退出当前应用。
- Choose Install APK for a trusted single APK. For F-Droid, install Java 17+, refresh the catalog and review the package before confirming. The catalog is filtered by the headset SDK and CPU capabilities. Compatibility is not guaranteed. 本地安装支持单个完整 APK。F-Droid 需要 Java 17 以上，先更新目录再核对安装信息。系统版本和 ABI 筛选无法保证每个应用都能运行。
- Open Keyboard for Windows, the Quest app or store search. Select Pinyin for Chinese. Hold Backspace to repeat. On the phone panel use the phone's own keyboard. 安卓中文输入使用临时文本助手。密码框和自绘输入框可能无法输入。退格支持长按，手机屏请使用手机输入法。
- Snap captures a panel or takes a timed left-eye view after 3, 5 or 10 seconds. PNGs go in 截图. Net battery watts are estimated from charge and voltage changes. They describe the battery, not USB input. 截图可选单屏或左眼视野倒计时。电量旁的功率根据电荷变化和电压估算，正数回充，负数掉电，不能当作 USB 输入功率。
- Third-party labels, content and certain low-level diagnostics may remain in the source language. 应用自己的内容、部分系统错误及第三方资料可能保留原语言。

## Setup and privacy / 安装与隐私

If first-run downloads fail, retry Verify tools. To see the full error, open PowerShell in the installation directory and run `.\scripts\Dependencies.ps1 -Runtime -Destination .`. The script restores missing files from pinned upstream packages. The Android tools are installed locally. Downloaded archives are cached in `%LOCALAPPDATA%\AetherDesk\Cache`.

如果首次下载失败，点「校验组件」重试。也可在安装目录运行上面的 PowerShell 命令查看详细错误。先核验下载包的 SHA-256，再运行其中的程序。组件压缩包会缓存到上述用户目录。

The installer creates a Start menu shortcut and installs under `%LOCALAPPDATA%\AetherDesk\0.1.0`. Portable users can choose any writable local directory. Screenshots, phone selection, app catalog, layout, logs and live state are local. Keep them private. Remove AetherDesk by stopping the desktop, backing up any presets or captures you want to keep, and removing the install folder and shortcut. ADB authorizations belong to Android and are revoked separately.

安装程序写入当前用户的上述目录并创建开始菜单快捷方式。便携包可放在有写入权限的本地目录。截图、手机选择、应用目录、屏幕布局、日志和运行状态请勿公开。卸载时先退出桌面，备份需要保留的预设和截图，再移除安装目录和快捷方式。安卓调试授权需在设备上另行撤销。
