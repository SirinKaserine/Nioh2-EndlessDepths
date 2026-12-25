"""Read-only native co-op diagnostics. Does not enable multiplayer or inject code."""
import argparse
import json
from pathlib import Path
import struct
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / 'SirinWeaponBag/Tools'))


def decode(network_state, local_slot, flags, role, tokoyo):
    if len(flags) != 4 or not 0 <= local_slot < 4:
        raise ValueError('Invalid native player slots')
    active = [i for i, flag in enumerate(flags) if flag & 1]
    return {
        'network_state': network_state,
        'native_online_play': network_state == 14 and bool(active),
        'local_slot': local_slot,
        'active_slots': active,
        'other_players': sum(i != local_slot for i in active) if network_state == 14 else 0,
        'role_raw': role,
        'native_host_role': role == 0,
        'native_guest_role': role in (1, 2),
        'tokoyo_mode_raw': tokoyo,
        'multiplayer_mod_supported': False,
    }


def snapshot(process):
    def number(address, fmt):
        data = process.read(address, struct.calcsize(fmt))
        if data is None:
            raise RuntimeError('Native snapshot unreadable')
        return struct.unpack(fmt, data)[0]
    base = process.base
    owner = process.u64(base + 0x1e19c90)
    if not owner:
        raise RuntimeError('Native owner not initialized')
    state = number(base + 0x1cef8f8, '<I')
    slot = number(base + 0x1cef902, '<B')
    flags = [number(base + 0x1ceed4c + i * 0x39c, '<B') for i in range(4)]
    result = decode(state, slot, flags, number(owner + 0x1d40, '<I'),
                    number(owner + 0x2040, '<B'))
    if process.u64(base + 0x1e19c90) != owner or number(base + 0x1cef8f8, '<I') != state:
        raise RuntimeError('Session changed during snapshot; retry')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pid', type=int, required=True)
    args = parser.parse_args()
    from live_probe import Process
    process = Process(args.pid)  # Verifies executable path, hash and native signature.
    try:
        result = snapshot(process)
    finally:
        process.close()
    result.update(schema=1, timestamp=time.strftime('%Y-%m-%dT%H:%M:%S%z'), pid=args.pid)
    folder = ROOT / 'Reports/Coop'
    folder.mkdir(parents=True, exist_ok=True)
    output = folder / f'snapshot-{args.pid}-{time.time_ns()}.json'
    output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'report': str(output), **result}))


if __name__ == '__main__':
    main()
