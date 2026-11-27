# MuMu Android 15 (KernelSU) 环境隐藏与硬件伪装套件

适用于 **MuMu Player Android 15.0（SDK 35）** 内置 **KernelSU（`ksud`）** 环境的一站式反检测、硬件属性修正、去广告与进程内 CPU/GPU 伪装仓库。

- **实测环境基线**：MuMu Player Android 15（`x86_64` 混合 `arm64-v8a`）、Linux 内核 `6.1.90-perf+`、`ksud 3.2.5`、默认机型模板 **Xiaomi 14 Ultra（`24031PN0DC` / `aurora`）**。
- **重要提醒**：**不要**把旧版 Android 12 K40S（`munch`）模块直接刷入 Android 15，避免 Android 12 系统指纹与 Android 15 系统版本冲突。

---

## 一、方案分层架构

```mermaid
flowchart LR
    K["Kernel 内核层<br/>PathMask (pathmask.ko)<br/>按 UID 隐匿 41 条 Root/MuMu 路径"] --> Z["Zygisk / 服务层<br/>Zygisk Next 1.5.0 (UM)<br/>ZN Audit Patch (logd)"]
    Z --> T["证明与网络层<br/>AlwaysStrong (TEESimulator + PIF)<br/>Random Hostname (net.hostname)"]
    Z --> P["系统属性与清理层<br/>fix_aurora_hardware<br/>remove_mumu_ads_a15"]
    Z --> X["进程内 Hook 层<br/>LSPosed-Irena + HMA-OSS<br/>AuroraSpoof (CPU / GPU / ABI)"]
```

---

## 二、仓库目录与模块清单

| 序号 / 目录 | 文件 | 模块 / 包 ID | 核心作用 |
| :--- | :--- | :--- | :--- |
| 1 | `1Zygisk-Next-1.5.0-843-5217106-release (3).zip` | `zygisksu` | 独立 Zygisk 实现，为 KernelSU 提供 Zygisk 注入与挂载卸载（`UM`） |
| 2 | `2+LSPosed开源社群魔改分支版本-v2.0.0-7316-Irena-release.zip` | `zygisk_lsposed` | LSPosed-Irena `v2.0.0 (7316)`，支持 Android 8.1~16 作用域 Hook |
| 3 | `3ZN-Audit-Patch-v1.2.0.zip` | `auditpatch` | 注入 `logd` 替换审计日志中的敏感上下文 |
| 4 | `4AlwaysStrong-v1.0.5-inject.zip` | `tricky_store` | TEESimulator 密钥硬件证明伪装 + PIF（已预置强制全链模式） |
| 5 | `5random_hostname.zip` | `random_hostname` | 开机随机化 `net.hostname`，防止网络侧泄露默认设备名 |
| 6 | `6pathmask_no_password.zip` | `pathmask` | MuMu `x86_64`（`6.1.90-perf+`）专用 `pathmask.ko`，内核 syscall 层隐藏 41 条路径 |
| 7 | `7fix_aurora_hardware.zip` | `fix_aurora_hardware` | 修正 `aurora` 模板的 `pineapple`/`qcom`、SoC `SM8650`、序列号及启动锁属性 |
| 8 | `8remove_mumu_ads_a15.zip` | `remove_mumu_ads_a15` | 空文件 `bind-mount` 屏蔽 5 个 MuMu 广告系统包（保留 VM 核心组件） |
| 可选（Zygisk） | `HMA-OSS-ZYGISK-oss-177-release.zip` | `hma_oss_zygisk` | HMA-OSS Zygisk 后端，配合 HMA-OSS App 拦截 `PackageManager` 包查询 |
| 可选（Xposed APK） | `AuroraSpoof-1.0.0.apk` | `io.aurora.spoof` | 作用域内伪装 `SM8650` / `PINEAPPLE` 8 核 ARM64 `/proc/cpuinfo` 与 `Adreno (TM) 750` |
| 源码 | `AuroraSpoof/` | — | `AuroraSpoof-1.0.0.apk` 完整 C（多架构 GOT Hook）+ Java 源码与 `build.ps1` |

---

## 三、已预置的定制改动说明

### 1. `6pathmask_no_password.zip`（`deny_packages.conf`）
原始安装包只含 `com.immomo.momo` 等未安装应用，导致开机解析 0 个 UID（`state=skipped-no-uids`）而不加载 `pathmask.ko`。本仓库版本已在 `deny_packages.conf` 中预置常见检测与校验包名：
- `com.byxiaorun.detector`（Ruru）
- `com.liuzh.deviceinfo`（设备信息X）
- `io.github.vvb2060.keyattestation`（Key Attestation）
- `io.github.vvb2060.mahoshojo`、`com.chunqiunativecheck`、`com.eltavine.duckdetector`、`luna.safe.luna`、`me.garfieldhan.holmes`、`com.immomo.momo`

> 如需对新安装的检测工具或业务目标 App 生效，需把其包名加入 `/data/adb/pathmask/deny_packages.conf` 并重启（或在 PathMask WebUI 中添加）。模块默认开机等待包解析最多 60 秒（`wait_seconds.conf=60`）。

### 2. `4AlwaysStrong-v1.0.5-inject.zip`（强制生成模式 `!`）
`AlwaysStrong` 开机会通过 `build_target_txt.sh` 重建 `/data/adb/tricky_store/target.txt`；模拟器无硬件 Keymaster 时，未带 `!` 的条目可能回退软件证明。本仓库已在包内同步调整：
- 在 `build_target_txt.sh` 的 `FORCED` 列表加入 `io.github.vvb2060.keyattestation`；
- 在种子 `target.txt` 中设置 `io.github.vvb2060.keyattestation!`。

> 对其他需要硬件认证伪装的目标 App，可在 `AlwaysStrong` WebUI 中设为 `gen` 模式，或在 `/data/adb/tricky_store/alwaysstrong/apps.map` 添加 `<包名>\t-|gen`。

### 3. `7fix_aurora_hardware.zip`（`aurora` 硬件与锁状态补全）
针对 MuMu Android 15 默认 `aurora` 模板中的异常与空值属性，在 `post-fs-data.sh` 与开机后的 `service.sh` 两阶段修正：
- `ro.board.platform`、`ro.product.board`：`Xiaomi` / `24031PN0DC` → `pineapple`
- `ro.hardware`：`Xiaomi` → `qcom`
- `ro.soc.manufacturer`、`ro.soc.model`：空 → `QTI` / `SM8650`
- `ro.serialno`、`ro.boot.serialno`：首次运行生成并持久化 8 位十六进制序列号至模块内 `serial`
- `ro.boot.verifiedbootstate=green`、`ro.boot.flash.locked=1`、`ro.boot.vbmeta.device_state=locked`、`ro.boot.veritymode=enforcing`
- `ro.vendor.build.security_patch`：开机后自动对齐 `ro.build.version.security_patch`（保留 `ro.hardware.egl=kona` 以维持模拟器渲染正常）

### 4. `8remove_mumu_ads_a15.zip`（广告系统包屏蔽）
在 `post-fs-data.sh` 将 `/data/local/.mumu_hide/empty.apk` 空文件 `bind-mount` 到 5 个非核心系统包：
- `com.mumu.store`、`com.mumu.acc`、`com.nemu.nlp`、`com.nemu.oaidmanager`、`com.mumu.shared.sdk`
- 严格保留 `com.netease.mumu.cloner`、`nemu-vinput-pack`、`nemu-vapi-android-pack` 等 VM 核心组件。

### 5. `AuroraSpoof-1.0.0.apk`（作用域内 CPU / GPU 伪装）
PC 模拟器运行在 `x86_64` 宿主机（如 Intel Core）上时，`resetprop` 无法更改内核 `/proc/cpuinfo` 和 OpenGL `GL_RENDERER` 字符串。`AuroraSpoof` 仅在 LSPosed 勾选的作用域 App 内工作，不会影响系统全局图形渲染与 `libhoudini`：
- **Native 白名单 GOT Hook**（`AuroraSpoof/jni/auroraspoof.c`，仅 Hook `libjavacore.so`、`libopenjdk.so` 与目标 App `/data/app/` 私有 `.so`）：
  - 将 `/proc/cpuinfo` 重定向为 8 核 `AArch64 Processor rev 1 (aarch64)` + `Qualcomm Technologies, Inc PINEAPPLE`；
  - 将 `/sys/devices/system/cpu/` 的 `present`/`possible`/`online`（`0-7`）、8 核 `core_id` 拓扑、三簇频点（`326MHz - 3302MHz`）和 `scaling_governor=schedutil` 模拟完整；
  - 拦截 `sysconf`、Native `uname`、`__system_property_get` 与 Native `glGetString`，并在 `dlopen` / `android_dlopen_ext` / `System.loadLibrary` 后自动刷新 Hook。
- **Java Hook**（`AuroraSpoof/src/io/aurora/spoof/AuroraHook.java`）：
  - 覆盖 `Build.HARDWARE/BOARD/SOC_MODEL/SUPPORTED_ABIS`、`Runtime.availableProcessors()`、`System.getProperty("os.arch")`、`Os.uname()`、`File.list()/listFiles()` 及 `GLES10` / `GLES20` / `GLImpl.glGetString()`（返回 `Qualcomm` / `Adreno (TM) 750`）。

---

## 四、快速安装与使用流程

### 方式一：KernelSU 管理器图形界面刷入
1. 在 MuMu 模拟器设置中开启 **Root 权限** 并重启，确认桌面存在 **KernelSU** 管理器。
2. 在 KernelSU →「模块」→ 本地安装，按 `1` ~ `8` 顺序刷入 `.zip`（`8` 号去广告按需可选；如需用 HMA-OSS，一并刷入 `HMA-OSS-ZYGISK-oss-177-release.zip`）。
3. 全部刷完后**重启模拟器**，开机后等待约 **60 秒**（让 `PathMask` 完成 UID 解析与内核模块加载）。

### 方式二：PowerShell + ADB 批量刷入
```powershell
$ADB = "adb"
$DEV = "127.0.0.1:7555"

& $ADB connect $DEV
$zips = @(
  "1Zygisk-Next-1.5.0-843-5217106-release (3).zip",
  "2+LSPosed开源社群魔改分支版本-v2.0.0-7316-Irena-release.zip",
  "3ZN-Audit-Patch-v1.2.0.zip",
  "4AlwaysStrong-v1.0.5-inject.zip",
  "5random_hostname.zip",
  "6pathmask_no_password.zip",
  "7fix_aurora_hardware.zip",
  "8remove_mumu_ads_a15.zip",
  "HMA-OSS-ZYGISK-oss-177-release.zip"
)

foreach ($z in $zips) {
  & $ADB -s $DEV push $z /data/local/tmp/mod.zip
  & $ADB -s $DEV shell "su -c 'ksud module install /data/local/tmp/mod.zip && rm -f /data/local/tmp/mod.zip'"
}

& $ADB -s $DEV shell "su -c 'svc power reboot || reboot'"
```

### 可选后续配置（CPU/GPU 伪装与应用列表隐藏）
1. 安装 `AuroraSpoof-1.0.0.apk`：
   ```powershell
   adb -s 127.0.0.1:7555 install -r AuroraSpoof-1.0.0.apk
   ```
2. 在 **HMA-OSS** 中创建黑名单模板（如 `block-root`），隐藏 `io.aurora.spoof` 等模块/工具包名，并勾选需要屏蔽包列表的目标 App。
3. 打开 **LSPosed 管理器** →「模块」→ 启用 **Aurora 硬件伪装** → 仅勾选需要伪装硬件信息的目标 App（例如已预置的推荐应用 `com.liuzh.deviceinfo`），**不要**把环境检测器本身勾进 Xposed 作用域。

---

## 五、从源码重新编译 `AuroraSpoof`

仓库内提供无 Gradle 依赖的轻量化构建脚本，依赖 **JDK 11+**、**Android SDK（Platform 35 + Build-Tools 35.0.0）** 与 **Android NDK**：

```powershell
# 在仓库根目录执行，输出根目录 AuroraSpoof-1.0.0.apk
.\AuroraSpoof\build.ps1
```

可用参数：`-SdkRoot`、`-BuildToolsVersion`、`-PlatformVersion`、`-Keystore`、`-KeystorePass`、`-OutApk`。

---

## 六、ADB 验证命令与实测输出

开机等待约 60 秒后执行：

```powershell
# 1. 验证 KernelSU、已加载模块与随机主机名
adb -s 127.0.0.1:7555 shell "su -c 'ksud -V; ls /data/adb/modules/; getprop net.hostname'"

# 2. 验证 PathMask 内核模块与生效 UID
adb -s 127.0.0.1:7555 shell "su -c 'lsmod | grep pathmask; sh /data/adb/modules/pathmask/lib/detect-loaded.sh status; cat /sys/module/pathmask/parameters/deny_uids'"

# 3. 验证 aurora 硬件属性与去广告状态
adb -s 127.0.0.1:7555 shell "su -c 'getprop ro.board.platform; getprop ro.hardware; getprop ro.soc.model; getprop ro.serialno; getprop ro.boot.verifiedbootstate; pm list packages | grep -iE \"mumu|nemu\"'"

# 4. 验证 AlwaysStrong 目标清单
adb -s 127.0.0.1:7555 shell "su -c 'cat /data/adb/tricky_store/target.txt'"
```

实测结果：
- **PathMask**：`lsmod` 显示 `pathmask` 已加载，`detect-loaded.sh status` 返回 `loaded`，41 条敏感路径按 `deny_uids` 拦截。
- **硬件属性与去广告**：`ro.board.platform=pineapple`、`ro.hardware=qcom`、`ro.soc.model=SM8650`、`ro.serialno` 为 8 位随机十六进制串、`ro.boot.verifiedbootstate=green`；`pm list packages` 仅余 `com.netease.mumu.cloner`。
- **Key Attestation (`2.0.4`)**：显示 **「Google 远程密钥配置」** 与 **「引导加载程序已锁定」**，证书链 `SERIALNUMBER=HIDDEN, T=TEE`。
- **Ruru (`V1.1.1`)**（启用 1~8 + HMA-OSS 后实测）：环境检测、PM 四项查询、Libc/Syscall 文件、Xposed/LSPatch/Magisk 等全部为 **`✓ 未发现`**。
- **设备信息X (`com.liuzh.deviceinfo`)**（启用 `AuroraSpoof` 后实测）：芯片页显示 `Qualcomm Technologies, Inc PINEAPPLE`、**`核心数: 8`**、`326MHz - 3302MHz`、`AArch64 Processor rev 1 (aarch64) - 64bit`、`arm64-v8a, armeabi-v7a, armeabi`、`schedutil` 与 **`Adreno (TM) 750` / `Qualcomm`**。

---

## 七、已知限制与注意事项

1. **Momo 4.4.1 兼容性**：原版 Momo 4.4.1 在 Android 15（`x86_64`）下会因 `linker64` 移除 `solist` 符号而在 `libmahoshojo.so` 发生空指针崩溃（`SIGSEGV`）；即使修补后在当前 Zygisk Next 隔离环境下仍会报告破坏行为，建议使用 Ruru、Key Attestation 等适配 Android 15 的检测工具。
2. **纯 `arm64-v8a` 转译应用**：部分无 `x86_64` 原生库且强依赖底层结构的 `arm64` 工具（如 `com.reveny.nativecheck`），在 `libhoudini` 转译下可能触发 Android 15 `libnativebridge.so` `SIGSEGV`，属架构转译层限制。
3. **`8remove_mumu_ads_a15.zip` 的挂载痕迹**：采用 `mount -o bind` 挂载空文件会在 `/proc/mounts` 留下 `/dev/block/sdc3 /system/priv-app/com.mumu.*.apk` 记录（不含 Root 关键词）；若强风控 App 严格检查 `/system/priv-app` 非标准挂载，可停用 8 号模块并用 HMA-OSS 隐藏包名替代。
4. **新装目标 App 的 4 处适配**：每当安装需要隐藏环境的业务 App 时，按需将其包名补充到 **PathMask**（`/data/adb/pathmask/deny_packages.conf`）、**HMA-OSS** 隐藏模板、**AlwaysStrong**（如需 `gen` 证明）以及 **AuroraSpoof** LSPosed 作用域（仅需伪装 CPU/GPU 且确定不触发 Hook 检测时）。
