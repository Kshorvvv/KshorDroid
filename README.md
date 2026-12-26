# KshorDroid

**在 Apple Silicon Mac 上，用一个带快捷栏的窗口背单词。** 这是基于 Android Emulator 和 [scrcpy](https://github.com/Genymobile/scrcpy) 的开源显示前端。当前重点适配百词斩，首个源码版本为 **0.9.0**。项目与百词斩、Google 及 scrcpy 官方无隶属关系。

| 场景 | 窗口中的操作和效果 |
| --- | --- |
| 横竖屏切换 | 第一颗按钮显示目标方向，也可按左 Option + R。横屏窗口放大时，右侧栏吸收多余宽度。 |
| 背诵和拼写 | 点「字号」调整安卓系统字号。建议从 125% 开始，设置会影响该虚拟机中的其他应用。 |
| 竖屏讲解和总结 | 在识别到的版式里额外放大正文，固定底部按钮。左 Option + L 开关，左 Option + D 换档。 |
| 动图突然变黑 | 根据图框和邻近内容识别短暂缺帧，优先沿用上一帧。正常动画继续播放。 |
| 暂停学习 | 最小化时请求模拟器暂停，恢复窗口时继续。暂停期间后台应用也会暂停。 |

## 构建和测试

需要 Apple Silicon Mac、可用的图形桌面、Xcode Command Line Tools、Python 3、uv、CMake 和网络。建议使用不含空格的源码路径。首次构建会下载校验过的 scrcpy、SDL、FFmpeg 源码，用 uv 在项目的 build 目录准备 Ninja。运行测试无需安卓账号。

```sh
git clone https://github.com/Kshorvvv/KshorDroid.git
cd KshorDroid
make check
make test
make package
```

只想测试黑帧保护时，可先运行 `make guard`，只需要 make 和支持 sanitizers 的 Clang。完整测试使用 macOS 的 AppKit 和 Metal。打包从 scrcpy 官方版本下载并核验 server，在本机生成临时签名的 `build/KshorDroid.app`。已有同名产物时会停止，请先自行移走旧产物。

## 第一次打开

1. 用 Android Studio 的设备管理器准备一台专用 AVD，名称为 `medium_tablet_storage_test`。基准配置为 Android 15 / API 35、Google Play 平板 ARM64 镜像、横屏 1792 × 1120、224 dpi、3 核和 3072 MiB 内存。可用 `~/Library/Android/sdk/emulator/emulator -list-avds` 检查内部名称。
2. 将 Android SDK 放在 `~/Library/Android/sdk`，安装 Emulator 和 Platform Tools。AVD 数据使用 `~/.android/avd`。通过自己的正规渠道在虚拟机内安装学习应用，完成首次设置后正常关掉该 AVD。
3. 运行 `open build/KshorDroid.app`。启动器只接管自己启动且名称匹配的新实例。目标应用未安装时可使用安卓桌面。关闭窗口会退出这台虚拟机，先保存当前进度。

**这里发布的是前端源码。** 需要自行准备模拟器、系统镜像和应用。项目不附带 APK、账号、学习记录、私有截图或已编译安装包。它不会自动答题。启动器会在本机的 `~/Library/Application Support/Android Study` 下保存显示偏好及启动日志。

## 当前限制

- 阅读放大依赖 1120 × 1792 竖屏画面和特定版式。遇到文字错位，用左 Option + L 恢复原显示。
- 黑帧保护只覆盖短时间异常。图框变化或持续黑屏仍可能漏过，极暗的内容也可能被短暂误判。
- 极端窗口比例仍可能留边。音频采用原始 PCM 和额外缓冲，流畅性与延迟会随主机负载变化。
- 本项目仍在适配中。欢迎通过 [Issues](https://github.com/Kshorvvv/KshorDroid/issues) 提供版式、方向、尺寸、版本和复现步骤，请先移除个人信息。

[维护与验证](docs/MAINTENANCE.md) · [更新记录](CHANGELOG.md) · [第三方声明](NOTICE) · [Apache-2.0](LICENSE)
