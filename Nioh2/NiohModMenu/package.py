"""Build the clean framework and the optional combined installer from allowlists."""
from pathlib import Path
import hashlib
import json
import shutil
import zipfile

root = Path(__file__).resolve().parent
game = root.parent
out = root / "Release"
out.mkdir(exist_ok=True)
framework = out / "Nioh2-ModMenu-0.1-preview.6"
combined = out / "Nioh2-ModMenu-Endless-1.2-preview.6"
depths = game / "EndlessDepths/Release/Nioh2-EndlessDepths-1.2.0-preview.1.zip"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def emit(base, items):
    for name, data in items.items():
        dest = base / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    archive = base.parent / (base.name + ".zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=8) as bundle:
        for name in sorted(items):
            bundle.write(base / name, base.name + "/" + name)
    with zipfile.ZipFile(archive) as bundle:
        assert bundle.testzip() is None
    print(archive, len(items), sha(archive))


def cmd(script, args=""):
    # Pure ASCII contents also work with Windows' legacy CMD code pages.
    return ('@echo off\r\nsetlocal\r\npowershell.exe -NoProfile -ExecutionPolicy Bypass '
            f'-File "%~dp0{script}" {args} %*\r\nset "result=%ERRORLEVEL%"\r\npause\r\nexit /b %result%\r\n').encode()


def powershell(path):
    return path.read_text(encoding="utf-8-sig").encode("utf-8-sig")


payload = {"d3d9.dll": root/"ThirdParty/UAL-x64.dll",
           "scripts/NiohModMenu.asi": root/"Build/NiohModMenu.asi"}
for mod in ("ROOM", "endless-depths", "jiehuo-icon", "weapon-bag"):
    payload[f"NiohModMenu/Manifests/{mod}.json"] = root/f"Manifests/{mod}.json"
items = {"Payload/" + k: v.read_bytes() for k, v in payload.items()}
items["package.json"] = json.dumps({"Version":"0.1-preview.6", "Files":[
    {"Path":key, "Hash":sha(path)} for key, path in payload.items()]}, indent=2).encode()
items["Setup.ps1"] = powershell(root/"Installer/Setup.ps1")
items["一键安装.cmd"] = cmd("Setup.ps1")
items["一键卸载.cmd"] = cmd("Setup.ps1", "-Uninstall")
items["使用说明.txt"] = (root/"Installer/使用说明.txt").read_text("utf-8").encode("utf-8-sig")
for name in ("NiohModMenu.h", "robe-example.json", "作者接入.txt"):
    items["SDK/" + name] = (root/"Examples"/name).read_bytes()
for name, src in (("Dear-ImGui.txt","imgui/LICENSE.txt"),("nlohmann-json.txt","json-LICENSE.txt"),
                  ("Ultimate-ASI-Loader.txt","Ultimate-ASI-Loader-LICENSE.txt")):
    items["Licenses/" + name] = (root/"ThirdParty"/src).read_bytes()
items["Licenses/MinHook.txt"] = (game/"EndlessDepths/BuildInputs/StandaloneBase-1.0.3/Licenses/MinHook-LICENSE.txt").read_bytes()
emit(framework, items)

merged = {"Framework/" + k:v for k,v in items.items() if not k.endswith(".cmd")}
with zipfile.ZipFile(depths) as archive:
    for name in archive.namelist():
        relative = name.split("/",1)[1]
        if relative and not name.endswith("/"):
            merged["Endless/" + relative] = archive.read(name)
wheel = root/"Build/Adapters/SirinWeaponBag.dll"
merged.update({"Bundle.ps1":powershell(root/"Installer/Bundle.ps1"),
               "Adapters/SirinWeaponBag.dll":wheel.read_bytes(),
               "Adapters/wheel.json":json.dumps({"Original":"EC342061A9B70F64F89631BF9078B3410C7AB1005251017C542BC21882E0843A",
                                                "Patched":sha(wheel)}).encode(),
               "一键安装.cmd":cmd("Bundle.ps1"),"一键卸载.cmd":cmd("Bundle.ps1","-Uninstall"),
               "使用说明.txt":items["使用说明.txt"] + (
                   "\n本版无尽深层调整\n\n"
                   "单机开启复仇后，战斗中使用道祖返回神龛会记住当前仍存活的 Boss。下一次下场时，若它仍在池内，就重新挑战它。\n"
                   "单独练习有自己的保存位置。两个常用预设在铃鹿处分别编辑，确认保存才会更新对应的预设。\n"
                   "常世同行中，大岳丸的开场形态随出场名单一起由房主同步。调整了斋藤义龙、牛头鬼和大岳丸在死亡时的常暗清理，以及连接中断后的操作恢复。"
                   "这几项已做离线检查，新版本的双人及三人实战仍待验证。组队请先在常世同行大厅集合。\n"
               ).encode("utf-8")})
emit(combined, merged)
