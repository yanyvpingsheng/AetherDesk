# Scenes and lighting · 场景和光影包

Open **Scene** on the VR toolbar. The previews show **Lanterns** and **Festival** on the top row, **Forest** and **Star Library** below. Choose a theme first, then set the sky and weather. Forest opens in daylight. Star Library opens at night, with rain and snow hidden indoors. **Shuffle** generates another variation. Changes are saved locally.

打开 VR 工具栏的「场景」。下图上排是「灯笼街」「祭典」，下排是「山林溪谷」「星穹书阁」。先选主题，再调天空和天气。山林溪谷默认选中「晴昼」，星穹书阁默认选中「星夜」，书阁内不显示雨雪。点「换一组」可生成同一主题的另一种布局。设置会保存在本机。

![Lanterns, Festival, Forest and Star Library · 灯笼街、祭典、山林溪谷、星穹书阁](images/themes.jpg)

Try **Festival → Sunset**, turn on **Model** and cycle **Look** to compare packs. For a night scene, try **Mods → Fireflies**. The three offline renders below show the same geometry with different material packs.

试试「祭典」和「落日」，打开「模型」，再连点「光影」切换风格。星夜时可到「插件」打开萤火虫。下图是同一场景套用三种自带光影包的离线渲染。

![Warm, cool and pixel material packs](images/materials.png)

## Files / 文件

Files live under `场景` next to the executable. A worker watches the configuration and active assets. Save a change and allow time to rebuild the scene. An invalid replacement keeps the previous usable view. Save a corrected file to retry. Back up files you want to keep before experimenting.

文件都在程序旁的 `场景` 文件夹。后台会检查设置和使用中的素材。保存后等场景重新生成。替换失败会保留可用画面，修正后重新保存即可。替换前可先备份原件。

| scene.ini | Values / 取值 |
| --- | --- |
| sky | 0 original / 原有 · 1 day / 晴昼 · 2 sunset / 落日 · 3 night / 星夜 |
| weather | 0 none / 无 · 1 rain / 雨 · 2 snow / 雪 |
| city | 0 off / 关闭 · 1 Lanterns / 灯笼街 · 2 Festival, Forest or Star Library, selected by `seed` / 祭典、山林溪谷或星穹书阁，由 `seed` 决定 |
| seed | 0–4294967295, decimal integer / 十进制整数 |
| model | 0 hidden / 隐藏 · 1 load `model.obj` / 显示模型 |
| pack | Folder name under `packs`, empty for the standard look. 写光影包目录名，留空使用默认效果。 |
| x, y, z | Seat-relative meters. Right is +X, up +Y, forward −Z. 座位为原点，右、上、前分别对应正 X、正 Y、负 Z。 |
| size, angle | Longest dimension in meters (0.01–30), yaw in degrees (−360 to 360). 最长边米数与水平旋转角度。 |

For compatibility with older desktops, `city` still accepts only 0–2. With `city=2`, the upper 12 bits of `seed` select **Forest** (`2920284160`–`2921332735`) or **Star Library** (`2921332736`–`2922381311`). The lower 20 bits vary the selected scene. All other seeds with `city=2` select **Festival**. Use **Shuffle** to stay within a theme.

为兼容旧版桌面，`city` 仍只接受 0–2。当 `city=2` 时，`seed` 的高 12 位标记主题。十进制值 `2920284160`–`2921332735` 对应山林溪谷，`2921332736`–`2922381311` 对应星穹书阁，其余值对应祭典。山林和书阁用低 20 位生成不同布局。用菜单的「换一组」可保留当前主题。

## Import a model / 导入模型

The static Wavefront OBJ importer reads vertex positions, optional RGB vertex colors and convex faces. Use triangles for complex surfaces. One model file, up to 12 MiB, 180,000 vertices and 120,000 triangles. It ignores external materials, animation and linked textures. If triangles share the same three vertex positions in any order, only the first triangle and its colors are kept. Partially overlapping faces still need cleanup in the source model.

静态 OBJ 支持顶点位置、可选顶点色和凸多边形。复杂表面建议先三角化。仅加载一个文件，最多 12 MiB、18 万个顶点和 12 万个三角形，不读取外部 MTL、动画和模型引用的贴图。如果多个三角面的三个顶点坐标完全相同，即使顶点顺序不同，也只保留第一片及其顶点色。部分重叠的面仍需在源模型里清理。

## Make a pack / 自制光影包

Copy `packs/暖金` to `packs/Amber`. Edit `look.ini` in UTF-8, one unique `key=value` per line. Try `fog=0.4` and `reflection=1.3`. The pack browser accepts up to 64 folders, each named with 1–32 Chinese characters, ASCII letters, digits, hyphens or underscores. The format is specific to AetherDesk. Minecraft packs and shaders are incompatible.

把 `packs/暖金` 复制为 `packs/Amber`，用 UTF-8 编辑 `look.ini`，每行一个参数，键名不要重复。例如把雾改为 `fog=0.4`，反射改为 `reflection=1.3`。目录名限 1 至 32 个汉字、英文字母、数字、短横线或下划线，最多识别 64 个包。这里使用以太桌面自己的格式，无法直接加载 Minecraft 的资源包或着色器。

| look.ini | Range / 范围 |
| --- | --- |
| exposure, contrast / 曝光、对比度 | 0.35–2 |
| saturation, reflection / 饱和度、反射 | 0–2 |
| fog / 雾 | 0–4 |
| red, green, blue / 各通道增益 | 0.25–2 |
| glow, sunlight / 光晕、日光 | 0–3 |
| texture / 纹理混合 | 0–1 |
| scale / 纹理缩放 | 0.05–32 |

If `texture` is positive, include a seamless `tile.png` beside `look.ini`, up to 2048 × 2048 and 16 MiB. The material changes the environment while screen contents retain their original colors.

当 `texture` 大于 0 时，旁边需要有 `tile.png`，宽高不超过 2048 像素，大小不超过 16 MiB。推荐可平铺的纹理。光影只影响环境，屏幕画面保留自身颜色。
