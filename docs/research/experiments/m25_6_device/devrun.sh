#!/bin/bash
# usage: devrun.sh <n>
set -u
n=$1; cd /c/Users/dendo/Documents/GitHub/cymatica
build/x64-release/apps/cymatica_game/cymatica_game.exe --cacp-run device_probe_v1 --device-usage games --device-capture-pcm --device-loopback < /dev/null > artifacts/cacp/m25_6_device_run$n.log 2>&1; echo "probe exit $?"
mkdir -p artifacts/cacp/m25_6_device/run$n docs/research/experiments/m25_6_device
cp artifacts/cacp/device_probe_v1_games_manifest.json artifacts/cacp/device_probe_v1_games_loopback.f32 artifacts/cacp/device_probe_v1_reference.f32 artifacts/cacp/m25_6_device/run$n/
cp artifacts/cacp/device_probe_v1_games_manifest.json docs/research/experiments/m25_6_device/run${n}_manifest.json
tools/pyenv/.venv/Scripts/python.exe -I -B docs/research/experiments/m25_device_baseline/analyze_loopback.py artifacts/cacp/m25_6_device/run$n/device_probe_v1_games_loopback.f32 artifacts/cacp/m25_6_device/run$n/device_probe_v1_reference.f32 docs/research/experiments/m25_6_device/run${n}_loopback_analysis.json > /dev/null
tools/pyenv/.venv/Scripts/python.exe -I -B - "$n" <<'PY'
import json,sys
n=sys.argv[1]; d='docs/research/experiments/m25_6_device/'
m=json.load(open(d+f'run{n}_manifest.json',encoding='utf-8')); a=json.load(open(d+f'run{n}_loopback_analysis.json',encoding='utf-8'))
c=m['device_clock']; p=m['pcm']; cb=m['callback']; r=m['run']; lb=m['loopback']
chk={
 'build_id 6ac2a11': str(m.get('build_id','')).startswith('6ac2a11'),
 'elapsed>=180': r['elapsed_s']>=180,
 'pcm golden': p['device_matches_golden'] and p['dropped_frames']==0,
 'underruns 0': cb['suspected_underruns']==0,
 'clock MEASURED': c['status']=='MEASURED' and not c['client_changed'] and c['failures']==0,
 'S1 coverage>=0.70': c['coverage']>=0.70,
 'S2 max_read<=200': c['max_read_interval_ms']<=200,
 'jumps>5ms 0': c['jumps_over_5ms_after_500ms']==0,
 'loopback clean': a['status']=='MEASURED' and not a['alignment_slips'] and a['residual_bursts']==0 and a['unexpected_silences']==0 and lb['overflow_frames']==0,
 'auto_routing off': c['auto_stream_routing'] is False,
 'volume unchanged': lb.get('endpoint_volume_unchanged') is True,
 'app cursor 1': all(abs(s['level']-1)<1e-6 for s in lb['sessions_at_start']['sessions']),
}
for k,v in chk.items(): print(('PASS ' if v else 'FAIL ')+k)
print('ALL', all(chk.values()))
print({'build_id':m.get('build_id'),'elapsed':r['elapsed_s'],'coverage':c['coverage'],'max_read':c['max_read_interval_ms'],'max_jump':c['max_jump_ms_after_500ms'],'deficit':c['final_deficit_ms'],'cb_max':cb['max_ms'],'interval_max':cb['max_interval_ms'],'gain':a['gain'],'residual_db':a['residual_db'],'vol':lb['endpoint_volume_at_start'].get('scalar'),'format':m['device']})
print('sessions', lb.get('sessions_at_start'), lb.get('sessions_at_stop'))
PY
