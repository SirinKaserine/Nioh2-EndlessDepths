"""Read the previously captured decoded game image; no process access/writes."""
from pathlib import Path
import struct,sys,json
here=Path(__file__).resolve().parent;root=here.parents[1]
sys.path.insert(0,str(root.parent/'SirinWeaponBag/Tools/python-packages'))
import capstone
raw=(root/'Research/initial/text.bin').read_bytes();rva=0x1000
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64);md.skipdata=True
assert raw[0x99f7a0-rva:0x99f7a0-rva+3]==bytes.fromhex('458bc8')
out=[]
for ins in md.disasm(raw[0x970000-rva:0x9b0000-rva],0x970000):
    if '+ 0xac]' in ins.op_str or ins.op_str in ('0x99f7a0','0x99f860','0x99f320'):
        at=ins.address
        lines=[f'{i.address:x} {i.mnemonic} {i.op_str}' for i in md.disasm(raw[at-48-rva:at+64-rva],at-48)]
        out.append('\n'.join(lines))
(root/'Research/coop06-realm-modulate-references.txt').write_text('\n\n'.join(out))
print(json.dumps({'references':len(out),'report':'Research/coop06-realm-modulate-references.txt'}))
