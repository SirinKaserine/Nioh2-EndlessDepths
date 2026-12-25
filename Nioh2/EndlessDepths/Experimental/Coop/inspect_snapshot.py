"""Disassemble the stored decoded .text snapshot with native unwind bounds."""
from pathlib import Path
import sys,struct,bisect
root=Path(__file__).resolve().parents[2];game=root.parent
sys.path.insert(0,str(game/'SirinWeaponBag/Tools/python-packages'))
import capstone,pefile
raw=(root/'Research/initial/text.bin').read_bytes();md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_64)
pe=pefile.PE(str(game/'nioh2.exe'),fast_load=True);pd=next(s for s in pe.sections if s.Name.startswith(b'.pdata')).get_data()
entries=[struct.unpack_from('<III',pd,i) for i in range(0,len(pd)-11,12) if struct.unpack_from('<I',pd,i)[0]]
starts=[r[0] for r in entries]
for arg in sys.argv[1:]:
    at=int(arg,16);begin,end,_=entries[bisect.bisect_right(starts,at)-1]
    if not begin<=at<end:begin,end=at,at+256
    rows=[f'{i.address:x} {i.bytes.hex()} {i.mnemonic} {i.op_str}' for i in md.disasm(raw[begin-4096:end-4096],begin)]
    target=root/'Research'/f'coop06-snapshot-{begin:x}.txt';target.write_text('\n'.join(rows));print(str(target),hex(end))
