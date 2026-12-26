# Desktop mods · 桌面插件

## 先试一个快捷页面

在 AetherDesk 安装目录的 `桌面插件` 文件夹中，新建 UTF-8 文件 `night-desk.json`。把下方 JSON 保存进去，稍等约 1.2 秒。插件页会出现「夜间书房」，主页会出现快捷入口。点击第一张卡片切换场景，再点第二张卡片切换夜空。修改文件后保存即可刷新，无需重启。删除 JSON 会移除页面，已应用的场景保持原样。

## Try a shortcut page

Save the following UTF-8 file as `桌面插件/night-desk.json` beside the installed launcher. After about 1.2 seconds, open **Night study** from the plugins page or its home shortcut. Use the first card to switch scenes, then the second to set the sky. Save edits to reload the page while AetherDesk stays open. Delete the JSON to remove the page. The scene you applied remains selected.

```json
{
  "title": {"zh":"夜间书房","en":"Night study"},
  "description": {"zh":"选择场景和天空。","en":"Choose the scene and sky."},
  "pin": true,
  "cards": [
    {
      "title": {"zh":"星穹书阁","en":"Astral Library"},
      "action": "scene:library",
      "label": {"zh":"进入","en":"Enter"}
    },
    {"title":{"zh":"夜空","en":"Night sky"},"action":"sky:night"},
    {
      "title": {"zh":"阅读提示","en":"Reading tip"},
      "description": {"zh":"两项设置可独立调整。","en":"Adjust each setting independently."}
    },
    {
      "title": {"zh":"记录书签","en":"Bookmark"},
      "action": "signal:bookmark",
      "label": {"zh":"发出信号","en":"Send signal"}
    }
  ]
}
```

## 文件格式 / File format

ID 来自文件名，示例为 `night-desk`。只扫描顶层的小写 `.json` 文件，最多 32 个，每个最大 32 KiB。文件名主体和信号名都限 1 到 32 个小写英文字母、数字、连字符或下划线。避开 Windows 保留名，例如 `con`、`nul`、`com1`。使用本地普通文件和目录，不支持符号链接及目录联接。

The filename supplies the page ID, here `night-desk`. Use at most 32 top-level files with a lowercase `.json` extension, up to 32 KiB each. IDs and signal names take 1–32 lowercase ASCII letters, digits, hyphens or underscores. Avoid Windows device names such as `con`, `nul` and `com1`. Use ordinary files and directories on a local drive. Symbolic links and junctions are rejected.

| 字段 / Field | 规则 / Rule |
| --- | --- |
| `title` | 必填，最长 64 / Required, up to 64 |
| `description` | 可选，最长 256 / Optional, up to 256 |
| `pin` | 布尔值，默认关闭，控制主页入口 / Boolean, defaults to false, controls the home shortcut |
| `cards` | 必填，1–16 张 / Required, 1–16 cards |
| `cards[].title` | 必填，最长 80 / Required, up to 80 |
| `cards[].description` | 可选，最长 384 / Optional, up to 384 |
| `cards[].label` | 可选，最长 32 / Optional button caption, up to 32 |
| `cards[].action` | 可选，下表中的一个值 / Optional, one value from the table below |

文本可写成单个字符串或含 `zh` 和／或 `en` 的对象。缺一种语言时使用另一种。每种语言按 UTF-16 代码单元分别计长，只接受单行文本。多余字段、非法操作、超限或未写完的页面会报错。文件写到一半时，当前会话暂时保留上一次成功加载的页面。建议在同一文件夹先写 `.tmp` 再原子替换。新插件默认启用，禁用后同目录保留 `<id>.off`，替换 JSON 仍保留开关。

Each text field accepts a string or an object containing `zh`, `en`, or both. A missing translation falls back to the other language. Use single-line text. Limits count UTF-16 code units per language. Unknown fields, unsupported actions, oversized files and incomplete pages count as errors. During an incomplete save, the current session keeps the last successfully loaded page. Prefer writing to a sibling `.tmp` file and replacing the JSON atomically. New plugins are enabled by default. Disabling creates a sibling `<id>.off` marker that survives JSON replacement.

| 功能 / Purpose | 操作 / Actions |
| --- | --- |
| 只读卡片 / Read-only card | 省略或空字符串 / Omit or use `""` |
| 导航 / Navigation | `home`, `screenshots`, `phone`, `plugins`, `updates` |
| 打开目录 / Open folder | `folder`, `shots-folder`, `scenes-folder`, `plugins-folder` |
| 检查更新 / Check updates | `check-updates` |
| 生活空间 / Living | `scene:courtyard`, `scene:penthouse`, `scene:resort`, `scene:cabin` |
| 二次元 / Anime | `scene:atelier`, `scene:station`, `scene:skies`, `scene:aquarium` |
| 经典与关闭 / Classic and off | `scene:lane`, `scene:festival`, `scene:forest`, `scene:library`, `scene:off` |
| 天气 / Weather | `weather:clear`, `weather:rain`, `weather:snow` |
| 天空 / Sky | `sky:day`, `sky:sunset`, `sky:night` |
| 本地事件 / Local event | `signal:<name>` |

## 事件桥 / Event bridge

上例最后一个按钮在明确点击时原子写入 `桌面插件/events/night-desk.json`。只保留最新一次点击。文件会保留到下次覆盖，读取方可以在启动时记住已有的 `nonce`，之后只响应变化。时间为 UTC。外部工具需自行启动，可以读取事件后更新页面的只读卡片。桌面插件只声明界面和操作，加载页面不会启动程序或发送事件。外部工具应校验 ID、信号名和允许执行的操作，不要把文件内容直接当命令执行。

The last button atomically writes `桌面插件/events/night-desk.json` on an explicit click. Each page keeps only its latest event. A separately running tool can remember the existing `nonce` on startup, respond to changes and update a read-only card in the page JSON. Timestamps use UTC. Loading a page does not launch programs or emit events. Treat the event as local input, validate IDs and names against your own allowed operations, and never execute event data as a command.

```json
{"id":"night-desk","name":"bookmark","utc":"2026-12-26T13:30:00.0000000Z","nonce":"91b140ad676e4f5a89b8e2065031ab05"}
```

需要在 VR 里绘制原生内容时，参阅 [VR 插件开发](PLUGINS.md)。For native drawing in VR, see [VR mods](PLUGINS.md).
