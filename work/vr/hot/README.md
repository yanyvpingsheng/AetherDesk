# AetherDesk 热更新

日常换场景可直接编辑 outputs/场景 中的 scene.ini、model.obj 和 packs 下的 look.ini、tile.png。工作线程读取变更，成功后在帧间提交。场景预设放到 outputs/插件/<id>，参考 examples/evening 和 [插件指南](../../../docs/PLUGINS.md)。预设不执行代码。

新增独立功能时优先使用 mods/ModApi.h，在 work/vr 目录用 PowerShell 7 运行 `./mods/Publish.ps1 -Id clock -Name 本地时钟 -On` 发布对应的 mods/Clock.cpp。新增功能须换成自己的 ID 和名称。默认开关只在初次发布时写入。原生 DLL 的权限和宿主相同，请先审查源码。插件卸载、重载时要释放 D3D 资源。测试可参考 mods/fulltest/Full.cpp 和 scene/tests/run.ps1。

本机功能改动在 work/vr 目录运行 `./compile.cmd hot`。常用入口包括 Features.h、Input.h、TextEntry.inl、Bar.h、Battery.h 的绘制部分、Keyboard.h、Apps.h、Market.h、MarketPaint.inl、Shutter.h。通过 Control::featureState 的自定义键保留会话值。需要立即重画时设置 barDirty、kb.dirty、phone.dirty 或 phone.market.dirty。面板尺寸由宿主确定。

- 该命令一起编译 hot/Feature.cpp 和 scene/Plugin.cpp，包含场景渲染、建筑生成、OBJ 解析及着色器。使用项目本机受保护的密钥签名，通过 pinned/Flow.exe 离线核验，再原子发布到 outputs/Link工具/VR/features。签名使用构建用户的本机密钥，普通使用者无需启动另一个程序。不要分发 keys 目录。
- 常驻程序只加载已签名且符合当前共享结构、编译器和运行库版本的模块。运行时检查 Link工具/VR/session.log 的 hot applied 或 hot reverted 行、版本前缀和进程号。程序没在运行时下次启动加载。保留原应用、布局和捕获，不必替换 EXE 或重启 Link。
- 模块只做同步工作。异步任务、触控、键盘发送、图标所有权等使用 HostBridge.h 的宿主接口。严禁在功能模块保存跨版本回调、线程、虚表对象或悬空指针。共用 /MD、x64、C++17。改变共享字段含义、类型、顺序或服务签名时需更新 hot/Contract.h 中的版本号并重新构建宿主。
- 运行 `./hot/tests/check.ps1` 做离线测试。它只写入 work 下的测试目录，模拟两版切换、输入、像素变化、损坏文件与回退。测试变体不发布到 outputs。测试后检查 `./check-desk.cmd`、`./hot/bridgecheck/build.cmd` 和对应功能的离线测试。
- 主程序管理 OpenXR、GPU、视频、采集、跨线程工作和共享状态。这些有变化时才需要 `./compile.cmd build` 重编，重新运行离线测试。宿主版本发布时将匹配的 hot/build/Flow.exe 固定到 hot/pinned/Flow.exe，并把发布 EXE 的 SHA256 写入 hot/pinned/host.sha256。常规热更新不要替换这两个文件。
- 签名校验或预检失败时保留当前代码。功能模块主动报告运行失败会切回上一版，进程级崩溃不在此保护范围内。若需要长久回退，可用签名发布函数重新发布此前通过核验的正式 DLL，保持原签名和版本文件。
