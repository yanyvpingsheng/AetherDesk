# VR 商店后端

Store.java 使用本机 Java 17 标准库，不另外打包 JRE 或第三方解析库。将工作目录切到此文件夹后，可按下面的命令构建。

```powershell
New-Item -ItemType Directory -Force -Path classes | Out-Null
javac --release 17 -encoding UTF-8 -d classes Store.java
jar --create --file Store.jar --main-class Store -C classes .
java -Xmx512m -jar Store.jar sync testcache
```

VR 前端可用 javaw.exe 启动独立子进程。在目录中预置 entry.jar、index-v2.json.gz、index-time.txt 和 catalog.tsv 即可离线查看上次同步的列表。

- `sync <目录>` 同步官方签名和目录，保留首次使用的签名时间与后续镜像新鲜度约束。缓存未变化时仍复核完整索引。
- `download <目录> <包名> <sha256>` 先复核签名及索引，再按匹配的候选包下载。核对长度和 SHA-256 后，保存到 `apk/<sha256>.apk`。不安装或执行下载的 APK。
- `status.tsv` 为单行 UTF-8 文本，三个字段依次为 busy、ok 或 error，进度百分数，中文状态。退出码 0 表示成功，1 表示操作出错，2 表示未能启动或创建状态文件，3 表示同一目录正在使用。
- `catalog.tsv` 每行十列，依次为包名、中文优先名称、简介、版本名、字节数、SHA-256、英文分类（半角逗号分隔）、许可证、APK 文件名和英文名称。
- `index-time.txt` 保存签名仓库时间戳对应的 UTC 日期。

只使用 F-Droid 主仓库及其列出的三处 HTTPS 镜像。校验入口签名时使用[官方发布的证书指纹](https://f-droid.org/docs/Running_a_Mirror/)，再按[官方索引格式](https://f-droid.org/en/docs/All_our_APIs/)验证解压后的完整 v2 目录。拒绝比现有官方签名时间早的目录以及超过 30 天的旧目录，后者可重新同步。

运行时读取已验证的 Quest 所报告的 Android API 和 ABI 列表。离线浏览默认使用 Android API 32 以及 arm64-v8a、armeabi-v7a 和 armeabi。选择主发行通道且系统版本、ABI 匹配的最高版本号 APK，同版本优先仓库指定签名和 ARM64 构建。跳过仓库明确标记 KnownVuln 的版本。属性匹配无法保证所有应用均能在头显中正常启动和操作。
