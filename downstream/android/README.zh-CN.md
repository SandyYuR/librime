# 中州鹅 Android 引擎 SDK

Android 引擎的源码、依赖构建和版本发布集中在本仓库。输入法固定引用本仓库 Release 的 `rime-android-sdk.zip` 及 SHA-256，不再检出 prebuilder 或 prebuilt。

## 构建

在 Linux 使用 Python 3.12 或以上、Git、Ninja、C++ 编译器、NDK `28.0.13004108` 和 CMake `3.31.6`：

```sh
export ANDROID_NDK_ROOT=/path/to/android-sdk/ndk/28.0.13004108
export CMAKE_BIN=/path/to/android-sdk/cmake/3.31.6/bin/cmake
export PATH="$(dirname "$CMAKE_BIN"):$PATH"
python3 downstream/android/build.py --abi arm64-v8a --work build/android
```

其他 ABI 为 `armeabi-v7a`、`x86`、`x86_64`。本地可以复用同一个 work 目录依次编译四 ABI，CI 使用独立矩阵。下载缓存位于 `~/.cache/rime-android-sources`，内容逐次按摘要校验；清空缓存后仍能从源码完整构建。

`sources.lock.json` 固定六个原生依赖、Boost 和三个插件的来源与摘要。构建不读取 prebuilt 归档，不追踪插件移动分支，不修改调用者的源码。核心源码从当前提交导出；插件只在隔离的源码副本内应用固定补丁。OpenCC 数据由本机工具从相同来源生成。

## 验证与发布

1. 在 `zhongzhou` 更新源码、必要的依赖锁及插件补丁，运行源码 CI 和 Android SDK CI。后者执行原生回归、四 ABI 完整编译与最终链接验证。
2. 核验 SDK CI 的 `rime-android-sdk` 产物。打包前验证每个静态库的全部 ELF 对象架构、库/接口摘要、工具链、依赖、OpenCC 数据完整性和必需的定制 API。
3. 在已验证提交上创建一个新的 `android-sdk-<日期>-<版本>` 标签；Android SDK CI 完成后自动发布该标签对应的 SDK。已发布标签和产物不覆盖；发现问题发布新版本。
4. 在输入法修改 `native/rime-sdk.lock.json` 的固定标签、源码提交与包摘要，运行下载校验、JNI 链接审计和 APK 回归。输入法更新只涉及源码仓库和输入法仓库。

SDK 包含七个静态库、头文件、OpenCC 数据、许可证和来源清单。引擎的 Android 日志由上游内置日志层直接交给系统 `liblog`。`libspdlog.a` 仍随包提供以兼容现有 SDK 文件清单。新版 SDK 接入中州鹅时，JNI 链接和审计需同步移除对 spdlog 对象参与链接的要求。每个 ABI 的 `source-manifest.json` 记录本仓库源码/官方基线、工具链、依赖及插件和补丁摘要。SDK 顶层清单再记录全部文件摘要。

## 外置引擎（.so 与提供方 APK）

除 SDK 外，本仓库还按输入法的外置引擎协议产出可导入的动态库和提供方 APK。工作流 `.github/workflows/android-engine.yml` 在推送 `zhongzhou` 或 `build/android-engine-*`，且改动匹配其 `paths` 列表时自动触发；目标为 `zhongzhou` 的 PR 也需匹配该路径列表。工作流用固定 NDK 与 CMake 编译 `arm64-v8a`，产出两个 artifact：`librime-arm64-so-<提交>` 与 `librime-arm64-apk-<提交>`。

默认分支 `zhongzhou` 中已声明 `workflow_dispatch`，可在 GitHub 网页手动构建：打开 **Actions → Android ARM64 engine → Run workflow**，在 **Branch** 中选择含此工作流及下游构建配方的分支，再点击面板中的 **Run workflow**。手动触发不受 `push` 的分支和路径过滤限制；例如可以选择 `fix/t9-tab-order-fuzzy`。`master` 保留官方源码，缺少此工作流和下游构建配方，不能直接用于该外置引擎构建。

```sh
python3 downstream/android/build.py --abi arm64-v8a --work build/android --jobs 2
python3 downstream/android/package_engine.py build/android/product \
  --commit "$GITHUB_SHA" --abi arm64-v8a --output dist/android-engine/so
python3 downstream/android/package_plugin_apk.py \
  --engine dist/android-engine/so/librime-<提交前8位>-arm64-v8a.so \
  --engine-manifest dist/android-engine/so/engine-manifest.json \
  --output dist/android-engine/apk --channel test
```

打包前校验：ELF 为 `ET_DYN`、LOAD 段按 16 KiB 页对齐、无可写可执行段、`GNU_STACK` 不可执行；`NEEDED` 只允许 `libandroid.so`、`libc.so`、`libdl.so`、`liblog.so`、`libm.so`、`libz.so`；禁止 RPATH/RUNPATH/TEXTREL；SONAME 固定 `librime.so`；导出符号只保留 `rime_get_api`。APK 包名 `org.rime.plugin.sandyyur.librime`，通过 `org.rime.plugin.MANIFEST` 被发现，meta-data 声明 `API_VERSION`、`RIME_API_ABI`、`SONAME`、`PLUGIN_ID`、`LIBRIME_VERSION` 与 `CHANNEL`。`package_plugin_apk.py` 需要 `ANDROID_SDK_ROOT`（build-tools 36.1.0、platforms/android-36）以及 `KEYSTORE_FILE`、`KEYSTORE_PASSWORD`、`KEY_ALIAS`、`KEY_PASSWORD`。

签名：仅 `zhongzhou` 分支且仓库配置了 `ANDROID_ENGINE_KEYSTORE_BASE64`、`ANDROID_ENGINE_KEYSTORE_PASSWORD`、`ANDROID_ENGINE_KEY_ALIAS`、`ANDROID_ENGINE_KEY_PASSWORD` 时使用发布密钥（`channel=release`）；其余情况每次生成临时 debug 密钥（`channel=test`）。外置引擎流程只上传 artifact，不创建 Release 或标签，与 `android-sdk.yml` 的 SDK 发布互不影响；已发布的 SDK 标签和产物仍不覆盖。

## Windows 本地开发

Windows 同样使用固定 NDK 和 CMake。配置 `RIME_HOST_CC` / `RIME_HOST_CXX` 为宿主 MSVC，`RIME_HOST_RC` / `RIME_HOST_MT` 为 Windows SDK 工具，并设置相应 INCLUDE/LIB；宿主只负责 OpenCC 数据工具，Android 库由 NDK Clang 交叉编译。

中州鹅工作区的 `tools-env.ps1` 从 `D:\GitHub\tools` 读取全部相关工具，`build-engine-local.ps1` 封装开发构建；`-BuildApp` 还会接入主应用 Debug 并运行 APK/链接门禁。

```powershell
python downstream/android/build.py --abi arm64-v8a --work D:/GitHub/tools/rime-build/windows --cache D:/GitHub/tools/rime-android-sources --jobs 4 --development
python downstream/android/package.py D:/GitHub/tools/rime-build/windows/product --commit <构建记录的基准提交> --development-output D:/GitHub/tools/rime-sdk-local --abis arm64-v8a
```

开发模式以临时 Git 索引导出当前源树，不改变真实暂存区或提交历史；未改的 C++ 输入保留时间戳，以便增量编译。Windows 安全复制内部链接内容，无需符号链接权限。锁和补丁按 Git 的 LF 字节校验，其他改动仍必须匹配摘要。

开发 SDK 明确记录 `development`、源树 SHA、ABI 和逐文件摘要。主应用需显式传 `-PlocalRimeSdkDir=...`，只允许 Debug；去掉参数恢复原发行锁。正式打包仍要求四 ABI、已提交源码，并拒绝开发输入。

## 迁移来源与署名

构建参数和插件/依赖补丁迁自 `SandyYuR/prebuilder@6ffb3f230260c53851d1e9ebc60d4edc7a2f868f`；其来源为 Fcitx5 for Android prebuilder。保留原补丁的作者署名，`librime-lua.patch` 的原作者为 Rocka。旧仓库及历史标签保留，支持重建此前发布版本。

## 依赖更新

用户词典管理通过 `GetUserDictList` 精确排除恢复流程保留的 `.temp` 临时库（默认落盘为 `.temp.userdb`），避免残留目录被列为正式词典；官方 PR #1247 截至本次同步仍未合入。枚举不删除目录，也不忽略其他以点开头的有效词典。`test/user_dict_manager_test.cc` 验证枚举、真实词典同步及仅有临时库残留时的处理。该源码补丁只有在重新构建并消费对应 SDK 后生效；应用侧捕获同步异常不能替代引擎更新。

临时库由 `UserDictManager::Restore` 在同步快照合并、词库恢复或旧格式升级时创建。整批同步先通过数据库自身的删除操作回收旧 `.temp`；恢复在打开临时库前安装清理守卫，拒绝复用未清空的旧内容，并把打开、占用及最终清理失败返回调用方。数据库实现不认识的文件只记录并保留，不递归删除。回归使用真实 LevelDB 验证普通词典备份、其他设备快照合并、坏库、占用、删除失败、重复恢复及正常库内容不丢失。

依赖不会自动跟随上游分支；`sources.lock.json` 的 URL 和 SHA-256 决定实际使用的源码。升级时同时更新版本或提交、源码 URL、源码摘要，检查本地补丁并更新其摘要。补丁或安装布局改变时一并调整构建配方。每次依赖升级都发布新的 SDK 标签，再由输入法更新 SDK 锁；已发布版本不覆盖。

2026-11-05 更新 Lua 5.4.7 → 5.4.9、Boost 1.90.0 → 1.92.0、OpenCC → 1.4.2，并同步 librime-lua、octagram、LevelDB 的固定上游提交。Lua 使用 lua.org 官方 5.4.9 源码包及最小 CMake 安装配方，保留 32 位 Android API 23 的文件定位兼容补丁；不跨越到 Lua 5.5。OpenCC 的 Android 库与主机生成工具使用同一版本源码。predict 无后续提交；yaml-cpp 0.9.0、Marisa 0.3.1 已是最新正式版，保持原版本。

2026-11-15 随上游日志迁移用 spdlog 1.17.0（提交 `79524ddd`）替换 glog 0.7.1：上游要求静态链接内置 spdlog，缺少 `deps/spdlog` 时配置直接失败。核心源码由 `git archive` 导出，不包含子模块，因此构建把依赖锁里的 spdlog 源码复制（Windows）或软链（Linux）到隔离源码副本的 `deps/spdlog`，同时按同一份源码单独安装 `libspdlog.a` 供 SDK 消费；两处编译选项一致，链接仍只使用 SDK 内的那一份。glog 补丁随之删除，主机回归改为初始化子模块。

2026-12-10 同步上游 `f28b6231` 后，内置日志接管 logcat，构建直接链接 `liblog`。核心源码导出和 Windows 回归构建已移除原先的 spdlog 接入，Android 最终链接也独立于该归档。SDK 来源锁继续固定随包归档的原版本。

同日按上游 PR #1274（head `e8401caa`，2026-11-25 由 `f70ae3c0` 合入上游）合入紧凑词条存储与两段式反向词典构建，降低全单音节方案的部署内存。新增构建路径在每次分配后重新取得 metadata 指针，并按偏移 Rebase 索引与词条列表，保持映射文件扩容重映射后的写入安全。该改动不改变 SDK 产物布局，但需要重新构建并发布新的 SDK 标签。

复用构建目录时，Boost 头文件缓存按源码摘要重新生成，避免依赖锁已更新而实际仍编译旧头文件。Android SDK CI 的主机回归使用 Ubuntu 系统依赖，不能替代升级组件在 Android 上的运行验证。

依赖配方的配置、编译和安装均限制 Git 向父目录查找，避免 OpenCC 在 CI 的嵌套源码目录中误用 librime 标签生成自身版本号。Android 库与主机工具都校验生成的 OpenCC 版本必须与依赖锁完全一致。

产物命名：

- 引擎：`librime-<提交前8位>-<abi>.so`
- 提供方 APK：`librime-engine-<提交前8位>-<abi>.apk`
