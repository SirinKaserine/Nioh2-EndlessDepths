"""Read native RTTI/vtables for the co-op floor-selector investigation."""
import json
from pathlib import Path
import struct
import sys

GAME=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(GAME/'SirinWeaponBag/Tools'))
import native_code as native

pe=native.PE
data=bytes(pe.__data__)
result=[]
for name in ['TokoyoCoopIori','TokoyoCoopDetailCondition','TokoyoCoopMatching']:
    pattern=f'.?AV{name}@Menu@@'.encode()
    offset=data.find(pattern)
    if offset<0:
        continue
    descriptor=pe.get_rva_from_offset(offset-16)
    needle=struct.pack('<I',descriptor)
    cursor=0
    while True:
        at=data.find(needle,cursor)
        if at<0:
            break
        cursor=at+1
        if at<12:
            continue
        col=at-12
        fields=struct.unpack_from('<6I',data,col)
        if fields[0]!=1 or fields[5]!=pe.get_rva_from_offset(col):
            continue
        reference=struct.pack('<Q',pe.OPTIONAL_HEADER.ImageBase+fields[5])
        start=0
        while True:
            address=data.find(reference,start)
            if address<0:
                break
            start=address+1
            table=pe.get_rva_from_offset(address+8)
            entries=[]
            for i in range(80):
                value=struct.unpack_from('<Q',data,address+8+i*8)[0]-pe.OPTIONAL_HEADER.ImageBase
                if not 0x1000<=value<0x14b0000:
                    break
                entries.append(hex(value))
            result.append(dict(name=name,offset=fields[1],vtable=hex(table),entries=entries))
print(json.dumps(result,indent=2))
