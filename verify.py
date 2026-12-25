"""Offline verification of the preview.1 build. Uses Python's standard library."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import struct

here = Path(__file__).resolve().parent
docs = here/'docs'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--out', type=Path, default=here/'out')
parser.add_argument('--menu', action='store_true')
parser.add_argument('--tests', action='store_true')
args = parser.parse_args()
out = args.out.resolve()
game = out/'Nioh2'
ed = game/'EndlessDepths'
coop = ed/'Experimental/Coop'
stage = coop/'UnifiedBuild/Source'
runtime = out/'Runtime/EndlessDepths/Build'

def require(ok, message):
    if not ok:
        raise SystemExit('Mismatch: '+message)

def read_json(path):
    return json.loads(path.read_text('utf-8-sig'))

def sha(data):
    return hashlib.sha256(data).hexdigest()

def text_section(path):
    data = path.read_bytes()
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    require(data[pe:pe+4] == b'PE\x00\x00', path.name+' header')
    count = struct.unpack_from('<H',data,pe+6)[0]
    optional = struct.unpack_from('<H',data,pe+20)[0]
    for index in range(count):
        offset = pe + 24 + optional + index*40
        if data[offset:offset+8].rstrip(b'\0') == b'.text':
            length, start = struct.unpack_from('<II',data,offset+16)
            return data[start:start+length]
    raise SystemExit('No .text section in '+path.name)

old = read_json(docs/'preview.1-manifest.json')
new = read_json(runtime/'unified-manifest.json')
require(old['release_version'] == new['release_version'] == '1.2.0-preview.1','version')
require(old['builder_sha256'] == sha((coop/'build_unified.py').read_bytes()),'builder')
for key,root in [('sources',coop),('presentation_sources',ed/'Source'),('stage_sources',stage)]:
    require(set(new[key]) == set(old[key]), key+' file list')
    for name,digest in new[key].items():
        require(sha((root/name).read_bytes())==digest, 'build manifest / '+name)
        if key == 'sources' and name=='native_party_test.cpp':
            continue  # The migrated test fixture differs from the historical one.
        if key == 'stage_sources' and name in ('rules.hpp','boss_catalog.hpp','endless_runtime.cpp'):
            continue  # These contain absolute include paths, compared below.
        require(old[key][name] == digest, 'historical manifest / '+name)
for name,expected in read_json(docs/'portable-inputs.json').items():
    if name=='native_party_test.cpp':
        data=(coop/name).read_bytes()
    else:
        data=(stage/name).read_bytes().replace(game.as_posix().encode(),b'{GAME}')
    require(sha(data)==expected,name)
print('Matched 36 generated files (3 paths normalized), 7 presentation inputs and 36/37 original co-op files.')
print('Verified the separately recorded native_party_test.cpp fixture.')
source = (stage/'endless_runtime.cpp').read_text('utf-8')
hooks = re.findall(r'MH_CreateHook\(\(void\*\)\(base\+0x(\w+)\),\(void\*\)&(\w+),\(void\*\*\)&(\w+)',source)
with (docs/'hooks.csv').open(encoding='utf-8-sig',newline='') as stream:
    rows = list(csv.reader(stream))[1:]
require(len(rows)==43 and [(int(r[1],16),r[2],r[8]) for r in rows]==[(int(n,16),f,s) for n,f,s in hooks], 'hook registrations')
print('Matched all 43 runtime hook registrations in order.')
for name,digest in {new['dll']:new['sha256'],**new['helpers']}.items():
    require(sha((runtime/name).read_bytes())==digest,'new runtime / '+name)
for name,digest in read_json(docs/'text-sha256.json').items():
    path=runtime/name
    if name=='dinput8.dll':
        path=out/'Runtime'/name
    if name=='NiohModMenu.asi':
        if not args.menu:
            continue
        path=game/'NiohModMenu/Build'/name
    require(sha(text_section(path))==digest.lower(),name+' .text')
    print(name, 'matches reference .text')
if args.tests:
    tests=read_json(coop/'Build/protocol-tests.json')['tests']
    require(len(tests)==11 and sum(t['checks'] for t in tests)==111201, 'test count')
    for t in tests:
        if t['test']=='rehearsal_test':
            require(t['late_start_2_and_3_players'] and t['post_handshake_timeout'], t['test'])
        else:
            require(t.get('status')=='passed',t['test'])
    print('11 offline test reports / 111201 checks')
print('Verified the reference build. Live game and network behavior were not tested.')

