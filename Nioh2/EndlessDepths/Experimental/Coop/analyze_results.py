"""Read exported diagnostic ZIPs without modifying their contents."""
import argparse
import collections
import json
from pathlib import Path
import struct
import zipfile


def failure_episodes(snapshots, origin):
    """Keep native commit/finalize separate from gauge replication on each PC."""
    episodes = []
    current = None
    zero_since = None
    previous_committed = False
    for row in snapshots:
        raw = bytes.fromhex(row['tokoyo_raw'])
        active = bool(raw[0])
        committed = active and bool(raw[6])
        gauge = struct.unpack_from('<I', raw, 0x14)[0]
        seconds = round((row['tick'] - origin) / 1000, 3)
        if active and gauge == 0:
            if zero_since is None:
                zero_since = seconds
        elif not committed:
            zero_since = None
        if committed and not previous_committed:
            current = dict(floor=row['floor'], committed_seconds=seconds,
                           gauge_at_commit=gauge, zero_seconds=zero_since,
                           finalized_seconds=None, lobby_seconds=None)
            episodes.append(current)
        if current:
            if active and gauge == 0 and current['zero_seconds'] is None:
                current['zero_seconds'] = seconds
            if active and raw[2] and current['finalized_seconds'] is None:
                current['finalized_seconds'] = seconds
            if not active and row['world'] == 0:
                current['lobby_seconds'] = seconds
                current = None
        previous_committed = committed
    return episodes


def analyze(path):
    with zipfile.ZipFile(path) as archive:
        names = {Path(n).name: n for n in archive.namelist()}
        summary = json.loads(archive.read(names['summary.json']).decode('utf-8-sig'))
        manifest = json.loads(archive.read(names['probe-manifest.json']).decode('utf-8-sig'))
        rows = [json.loads(line) for line in archive.read(names['coop-probe.ndjson']).decode('utf-8-sig').splitlines() if line.strip()]
    counts = collections.Counter(r.get('event') for r in rows)
    snapshots = [r for r in rows if r.get('event') == 'native_session_snapshot']
    origin = snapshots[0]['tick'] if snapshots else 0
    transitions, deaths, gauge_zero, simultaneous = [], [], [], []
    committed, finalized, lobby_after_failure = [], [], []
    previous_state = previous_dead = None
    for r in snapshots:
        raw = bytes.fromhex(r['tokoyo_raw'])
        gauge = struct.unpack_from('<I', raw, 0x14)[0]
        seconds = round((r['tick'] - origin) / 1000, 3)
        state = (r['world'], r['floor'], r['network_state'], r['native_enemy_slot'], raw[0], gauge == 0, raw[6], raw[2])
        if state != previous_state:
            transitions.append(dict(seconds=seconds, world=state[0], floor=state[1], network_state=state[2], enemy_slot=state[3], tokoyo=state[4], gauge=gauge, failure_committed=bool(raw[6]), failure_finalized=bool(raw[2])))
            previous_state = state
        dead = tuple(p['index'] for p in r['players'] if p['present'] and p['dead'] == 1 and p['hp'] <= 0)
        if dead != previous_dead:
            deaths.append(dict(seconds=seconds, dead_slots=dead, gauge_candidate=gauge))
            previous_dead = dead
        if raw[0] and gauge == 0:
            gauge_zero.append(seconds)
            if len(dead) >= 2:
                simultaneous.append(seconds)
        if raw[0] and raw[6]:
            committed.append(seconds)
        if raw[0] and raw[2]:
            finalized.append(seconds)
        if committed and not raw[0] and r['world'] == 0:
            lobby_after_failure.append(seconds)
    completed = [r for r in rows if r.get('event') == 'rehearsal_group_complete']
    runs = []
    current_run = None
    for row in rows:
        if row.get('event') == 'party_bound':
            current_run = dict(lobby=row['a'], host=bool(row['c']),
                               bound_seconds=round((row['tick']-origin)/1000,3),
                               handshake=False, completed_groups=0)
            runs.append(current_run)
        elif row.get('event') == 'party_left':
            current_run = None
        elif current_run and row.get('event') == 'handshake_ready':
            current_run['handshake'] = True
        elif current_run and row.get('event') == 'rehearsal_group_complete':
            current_run['completed_groups'] = max(current_run['completed_groups'], row['a'])
    return dict(file=str(path.resolve()), pid=summary.get('pid'), events=dict(counts),
                probe_sha256=manifest.get('sha256'), rehearsal_runs=runs,
                max_reported_party_members=max((r['a'] for r in rows if r.get('event')=='native_party_observed'), default=0),
                depths_floors_seen=sorted({r['floor']-108 for r in snapshots if 109<=r['floor']<=138}),
                depths_floors_with_completion_flag=sorted({r['floor']-108 for r in snapshots if 109<=r['floor']<=138 and r['world']==3 and r.get('batch_done')}),
                rejected_packet_kinds=dict(collections.Counter(r['a'] for r in rows if r.get('event')=='packet_rejected')),
                failure_episodes=failure_episodes(snapshots, origin),
                rehearsal_groups_completed=max((r['a'] for r in completed), default=0),
                bound_lobbies=sorted({r['a'] for r in rows if r.get('event') == 'party_bound'}),
                snapshots=len(snapshots), duration_seconds=round((snapshots[-1]['tick']-origin)/1000,3) if snapshots else 0,
                transitions=transitions, death_transitions=deaths,
                first_gauge_zero_seconds=gauge_zero[0] if gauge_zero else None,
                first_both_dead_after_zero_seconds=simultaneous[0] if simultaneous else None,
                first_committed_failure_seconds=committed[0] if committed else None,
                first_finalized_failure_seconds=finalized[0] if finalized else None,
                first_lobby_after_failure_seconds=lobby_after_failure[0] if lobby_after_failure else None,
                max_native_enemy_slot=max((r['native_enemy_slot'] for r in snapshots), default=0),
                last_observed_status=summary.get('last_observed_status'), controller_error=summary.get('controller_error'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archives', nargs='+', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    report = dict(results=[analyze(p) for p in args.archives], gameplay_enabled=False,
                  conclusions=[
                      'Rehearsal completion validates control messages, not native enemy synchronization.',
                      'Gauge zero alone is not proof of native whole-party failure.',
                      'Missing native_actor events mean live HP/Ki compensation is not validated.',
                      'Graphics fingerprints alone do not establish map and collision compatibility.',
                  ])
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False)+'\n', encoding='utf-8')
    print(json.dumps([dict(pid=r['pid'], groups=r['rehearsal_groups_completed'], snapshots=r['snapshots'], actor_samples=r['events'].get('native_actor',0), first_zero=r['first_gauge_zero_seconds'], first_both_dead_after_zero=r['first_both_dead_after_zero_seconds']) for r in report['results']]))
