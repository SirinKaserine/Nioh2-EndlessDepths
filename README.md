# 仁王 2 · 无尽深层

**Endless Depths for Nioh 2** · Windows x64 · Steam 1.28.08 · 1.2.0-preview.1

无尽深层让已通关深处 30 层的角色从选层页进入连续的 Boss 战。单人和常世同行共用一个运行库，分别处理轮换、队伍同步和失败重试。仓库还包含 Boss 标签、同行显示、独立加载器及可选的 NiohModMenu 菜单框架。

[构建和验证](#构建和验证) · [43 个运行库 Hook](docs/hooks.csv) · [源码导航](docs/source.md) · [第三方声明](THIRD_PARTY.md)

## 构建和验证

在 Windows x64 上使用 Python 3.12 和 Zig 0.13.0。编译时无需安装游戏或 Steam。将 Zig 的完整发行目录放在源码树外，保留 `zig.exe` 旁的 `lib`。在仓库根目录用 PowerShell 执行以下命令。示例中的 Zig 路径可自行替换。

```powershell
python .\build.py --zig C:\zig-0.13.0\zig.exe --tests --menu
python .\verify.py --tests --menu
python -B .\Nioh2\EndlessDepths\Tests\test_coop_snapshot.py
```

如果 Zig 在 PATH 中，可以省略 `--zig`。只编译无尽时，两条命令都省略 `--menu`。构建脚本会将编译器、所需源码和缓存放在新建的 `out` 中，已有目录不会被覆盖。再次构建时，给前两条命令指定相同的新目录，例如 `--out C:\ed-build2`。使用较短的工作目录有助于避开 Windows 路径长度限制。

| 生成位置 | 用途 |
| --- | --- |
| `out/Runtime/` | 从源码生成的 7 个运行文件，含新编译的 dinput8.dll 和默认配置 |
| `out/Nioh2/EndlessDepths/Experimental/Coop/UnifiedBuild/Source/` | 实际参与统一版编译的源码 |
| `out/Nioh2/EndlessDepths/Experimental/Coop/Build/protocol-tests.json` | 传入 `--tests` 后的离线测试结果 |
| `out/Nioh2/NiohModMenu/Build/NiohModMenu.asi` | 传入 `--menu` 后生成的可选菜单组件 |

构建不会安装文件、启动游戏或连接联机房间。**请勿把输出直接覆盖到已有模组环境。** dinput8.dll 可能已由其他加载器占用。使用自有加载器时可参考 [Loader SDK](Nioh2/EndlessDepths/Release/EndlessDepths-Loader-SDK-1.0)。联机验证应让所有参与者使用同一批构建的运行文件。

## 版本与测试范围

- 本次导出的统一版版本为 `0.8.0`，菜单接口为 `menu_api = 1`。[基线清单](docs/preview.1-manifest.json) 来自 preview.1。
- Windows 独立复编已通过 11 个离线测试程序的 111,201 项检查，以及 5 个会话快照单元测试。没有在本次复编中做实机、帧率或多人联机验证。
- `verify.py` 用于复核未改动的基线。它核对生成输入、43 个 Hook 的注册顺序、构建清单和 PE 代码段。运行库、两个显示程序、加载器和菜单的 `.text` 均匹配各自参考文件。构建时间、调试标识等会使整文件哈希变化。修改源码后请根据变更重新审查差异。
- 这里提供可编译的源码。旧安装器用到的归档二进制、第三方加载器、游戏文件、玩家配置、账号记录和测试日志均未纳入。旧打包脚本的依赖见[源码导航](docs/source.md)。

## 参与开发

提交兼容性问题时，请说明游戏版本、加载顺序、运行库版本、单人或房主及客机角色，以及最短复现步骤。请先从日志中移除账号、个人目录和存档内容。涉及新 Hook 的改动，请说明原函数调用次数、失败回退和联机权限变化。

项目自有代码采用 [MIT License](LICENSE)。第三方组件及游戏兼容数据的归属见[第三方声明](THIRD_PARTY.md)。

