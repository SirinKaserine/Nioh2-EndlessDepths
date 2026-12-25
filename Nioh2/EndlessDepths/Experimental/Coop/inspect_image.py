"""Read-only disassembly of the verified, decrypted running game; bounded ranges."""
import hashlib, sys
from pathlib import Path
HERE = Path(__file__).resolve().parent
GAME = HERE.parents[2]
sys.path.insert(0, str(GAME / 'SirinWeaponBag/Tools/python-packages'))
sys.path.insert(0, str(GAME / 'SirinWeaponBag/Tools'))
from live_probe import Process
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
process = Process(int(sys.argv[1]))
md = Cs(CS_ARCH_X86, CS_MODE_64)
for value in sys.argv[2:]:
    start, size = (int(x, 16) for x in value.split(':'))
    assert 0 < start < 0x1800000 and 0 < size <= 0x4000
    code = process.read(process.base + start, size)
    assert code and len(code) == size
    lines = [f'{i.address:x} {i.bytes.hex()} {i.mnemonic} {i.op_str}' for i in md.disasm(code, start)]
    out = GAME / 'EndlessDepths/Research' / f'coop06-{start:x}.txt'
    out.write_text('\n'.join(lines), encoding='utf-8')
    print(out.name, code[:16].hex(), len(lines))
process.close()
