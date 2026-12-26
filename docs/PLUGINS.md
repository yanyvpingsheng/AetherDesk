# Mods · 插件开发

## Try a scene preset / 先试一个预设

1. Copy the whole `examples/evening` folder into `插件` beside AetherDesk.exe. For a source build this folder is `outputs/插件`. The final path ends in `插件/evening/preset.ini`.
2. Release the grips and triggers. After about a second open **Mods**, page to the new entry, enable it and choose **Apply**. The sky changes to sunset and the current model appears above the city.
3. Removing the folder removes the menu item. The applied scene remains in `场景/scene.ini` until changed. Use Scene → Reset to return to the original background.

把 `examples/evening` 整个复制到程序旁的 `插件` 目录。松开扳机和握把，等约一秒，打开「插件」翻页找到「晚霞小岛」，启用并点「应用」。移走文件夹可移除菜单项，已经应用的场景会保留，想恢复默认背景可点「场景 → 恢复原有」。

For another preset, create a folder with a unique ID of 1–40 lowercase ASCII letters, digits, underscores or hyphens. Use UTF-8 without a BOM. Use one line with **no trailing newline** for `name.txt` (short display label) and `enabled.txt` (`1` or `0`). Copy a known good `scene.ini` to `preset.ini`, up to 8 KiB. The preset refers to the installation's shared OBJ and packs. See [scene fields](SCENES.md).

自制预设请用 1 到 40 位小写英文字母、数字、短横线或下划线作为目录名。用 UTF-8 无 BOM 保存三个文件。`name.txt` 只写名称，`enabled.txt` 只写 1 或 0，末尾均不要换行。`preset.ini` 可从已调好的 scene.ini 复制，最大 8 KiB，沿用安装目录里的共享模型和光影包。

## Native C++17 / 原生插件

Native code runs inside the VR process with the same permissions. Review the source before compiling. The downloadable host accepts modules signed with the release key. To develop your own modules, [build the host from source](BUILD.md). The first build creates a separate local key under `work/vr/hot/keys` protected with Windows DPAPI. Keep that folder private. Your modules load into your own host build.

原生插件与桌面进程权限相同。下载版只信任发布密钥签名的模块。开发者按[构建指南](BUILD.md)编译一份自己的桌面，首次编译生成本机密钥。密钥目录不要分享，勿编译不信任的代码。普通场景预设不需要签名。

From `work/vr`, duplicate `mods/Clock.cpp` as `mods/myclock.cpp`. Change its API table ID from `"clock"` to `"myclock"`. Use a lowercase letter as the first character. Edit the clock behavior, then run the following command in PowerShell 7.

```powershell
.\mods\Publish.ps1 -Id myclock -Name "My clock" -On
```

The script builds, signs and publishes the module. Run it again to hot-reload code changes. `-On` only affects the first installation. Subsequent builds preserve the saved toggle. The plugin's own volatile state can reset on reload.

在 `work/vr` 下，将 `mods/Clock.cpp` 复制成 `mods/myclock.cpp`，把 API 表中的 `"clock"` 改成 `"myclock"`，修改功能后运行上面的命令。文件名、ID 和发布参数要一致，首字符用小写字母。再次发布即可热加载，开关状态保留，插件临时状态可能重置。

| Callback | Contract |
| --- | --- |
| `create` | Allocate state on the worker. Avoid the immediate device context. |
| `tick` | Read the current frame and button click. Return short UI text and optional scene changes. Keep unused scene requests at −1. |
| `draw` | Optional per-eye rendering after the world and before desktop panels. Preserve the host's GPU state. |
| `destroy` | Free state and GPU resources. Retain no host pointers or callbacks across versions. |

See [ModApi.h](../work/vr/mods/ModApi.h), [Clock](../work/vr/mods/Clock.cpp), [Focus](../work/vr/mods/Focus.cpp) and [Fireflies](../work/vr/mods/Fireflies.cpp). A packaged copy of the header and Clock.cpp is under `examples`. Keep callbacks short and exception-free. Validation can reject invalid signatures or incompatible APIs. Native code is not sandboxed and a crash can still end the session.

`create` 在工作线程创建状态，`tick` 每帧处理点击、文字和场景请求，`draw` 可为左右眼分别绘制内容，`destroy` 释放资源。不要保留宿主传来的指针或跨版本回调，不要让异常穿过接口。更改底层设备传输、OpenXR 会话或共享接口仍可能需要重建并重启宿主。
