# 从源码定位统一版行为

下表路径以 [Nioh2/EndlessDepths](../Nioh2/EndlessDepths) 为起点。`Coop` 表示 `Experimental/Coop`，`Stage` 表示构建副本中的 `Experimental/Coop/UnifiedBuild/Source`。定位 [Hook 表](hooks.csv) 里的行号时请用 Stage。原始输入和最终生成文件的行号不同。

| 关注点 | 从这里开始 |
| --- | --- |
| 运行库入口与注册 | [单人输入](../Nioh2/EndlessDepths/Source/endless_runtime.cpp) → [统一版构建器](../Nioh2/EndlessDepths/Experimental/Coop/build_unified.py) → `Stage/endless_runtime.cpp` |
| Boss 规则与配置 | `Source/rules.hpp`、`boss_catalog.hpp`、`pool_config.hpp`、`settings.hpp` |
| 传送和道具 | 比对 `Source/fast_travel.hpp` 与 `Stage/fast_travel.hpp`，再看 `Coop/native_battle_adapter.hpp` 和 `battle_rules.hpp` |
| 大厅、握手与战斗 | `Coop/steam_transport.hpp`、`protocol.hpp`、`host_party.hpp`、`battle_session.hpp`、`native_retry.hpp` |
| 游戏版本与入口兼容 | `Source/native_signatures.hpp`、`known_hook_compat.hpp`、`known_hook_chain.hpp`、`Coop/unified_hooks.hpp` |
| 覆盖窗口与菜单 | `Source/boss_labels.cpp`、`Coop/battle_display.cpp`、`Source/framework_counters.hpp`、[菜单源码](../Nioh2/NiohModMenu/Source) 和 [SDK 示例](../Nioh2/NiohModMenu/Examples) |

## 构建依赖

1. [build.py](../build.py) 先从 MinHook 的 C 源码编译四个 x64 对象。保留 `SirinWeaponBag/Tools` 目录名是为了兼容原工程的相对路径。无需安装武器包。
2. 旧 `build_battle.py` 包含源文件生成和历史 0.6 DLL 编译两个阶段。当前头文件已不适配后一个阶段。根脚本只在输出副本运行前一段，保留其校验，生成 `BattleBuild/Source/endless_runtime.cpp`。统一构建器只从中提取联机版 `unload_old`。
3. `build_unified.py` 在单人输入的 35 个注册点上移除 `recalculate_stats`，加入 9 个同行注册点，统一运行库共 43 个。79 处启动校验中有 36 处只校验。菜单框架有独立的帧末等处理，不计入 43 个。
4. 核心和两个窗口程序由原统一构建器编译。独立输入代理由 `Tools/build_standalone_loader.py` 编译。默认配置来自预览版打包规则。菜单构建还会从自身源码生成界面字符表。
5. `--tests` 运行原 `build_tests.py`，包括队伍和协议模拟。菜单的 `registry_test.cpp` 依赖外部 ROOM 配置。旧性能对照脚本依赖早期备份，保留的 `PerformanceBuild/performance_paths.cpp` 供查阅。

## 如何理解校验结果

统一构建器和 7 份显示输入与发布清单一致。37 份同行输入中，`native_party_test.cpp` 的模拟测试数据经过迁移处理，单列校验。这份文件不参与运行库编译。36 份生成输入中，三个绝对 include 路径随构建目录变化。[可移植校验值](portable-inputs.json) 将这些文件中的游戏根目录统一替换成 `{GAME}` 后计算。原始发布目录的中间 BattleBuild 文件没有留存，重新生成的中间文件与清单的整文件指纹不同。最终的 36 份 Stage 文件已核对。

[代码段校验值](text-sha256.json) 按 PE 节表的 `PointerToRawData` 与 `SizeOfRawData` 计算。对照项为 preview.1 的运行库和两个显示程序、旧独立包中的 dinput8.dll，以及配套的菜单 preview.6。代码段相同不保证两份 DLL 能通过所有联机指纹检查。

## 历史脚本与外部输入

- `--package` 仅供已有 `BuildInputs/StandaloneBase-1.0.3` 完整归档的维护者复核旧安装器。公开树请使用默认构建。默认生成的 Runtime 自带新编译的代理，旧打包器则复用归档代理。
- 目录里的版本化 README、命令文件和安装器脚本描述各自的历史版本。它们可能需要旧的包、诊断工具、游戏文件或本机环境。开发入口以仓库根目录的脚本为准。
- 菜单的 `package.py` 还依赖其他模组的声明、加载器及适配二进制。仅提供无尽的菜单清单与作者示例。可选旧录像模块需另备 ScreenRecorderLib 7.0.1 x64。上述文件都不影响统一运行库和 ASI 的编译。

