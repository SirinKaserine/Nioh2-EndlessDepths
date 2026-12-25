"""Exercise the distributed Windows PowerShell installers against an isolated game."""
from pathlib import Path
import shutil
import subprocess
import tempfile

here = Path(__file__).resolve().parent
build = here/"Release/Nioh2-ModMenu-Endless-1.2-preview.6"
game = here.parent


def invoke(script, root, *extra, success=True):
    result = subprocess.run(["powershell.exe","-NoProfile","-ExecutionPolicy","Bypass","-File",
                             str(script),"-GamePath",str(root),*extra], capture_output=True)
    assert (result.returncode == 0) == success, result.stdout + result.stderr


with tempfile.TemporaryDirectory(prefix="nmf-installer-test-") as tmp:
    root = Path(tmp).resolve()
    assert root.parent == Path(tempfile.gettempdir()).resolve()
    shutil.copyfile(game/"nioh2.exe",root/"nioh2.exe")
    setup=build/"Framework/Setup.ps1"
    (root/"d3d9.dll").write_bytes(b"unrelated mod")
    invoke(setup,root,success=False)
    assert (root/"d3d9.dll").read_bytes()==b"unrelated mod"
    (root/"d3d9.dll").unlink()
    invoke(setup,root)
    invoke(setup,root)
    cfg=root/"NiohModMenu/Config/other.ini"
    cfg.parent.mkdir()
    cfg.write_text("[Settings]\nEnabled=0\n")
    asi=root/"scripts/NiohModMenu.asi"
    original=asi.read_bytes()
    asi.write_bytes(b"external change")
    invoke(setup,root,"-Uninstall",success=False)
    assert asi.read_bytes()==b"external change"
    asi.write_bytes(original)
    invoke(setup,root,"-Uninstall")
    assert cfg.is_file() and not asi.exists() and not (root/"d3d9.dll").exists()
    wheel=root/"SirinWeaponBag/Installed/SirinWeaponBag.dll"
    wheel.parent.mkdir(parents=True)
    source=game/"SirinWeaponBag/Build/SirinWeaponBag.dll"
    shutil.copyfile(source,wheel)
    invoke(build/"Bundle.ps1",root)
    assert wheel.read_bytes()==(build/"Adapters/SirinWeaponBag.dll").read_bytes()
    invoke(build/"Bundle.ps1",root)
    invoke(build/"Bundle.ps1",root,"-Uninstall")
    assert wheel.read_bytes()==source.read_bytes() and cfg.is_file()
    assert not (root/"EndlessDepths/Build/EndlessRuntime.dll").exists()
    assert not asi.exists()
print("Framework/combined installation, repeated installation, conflict, uninstall, settings and wheel restoration passed.")
