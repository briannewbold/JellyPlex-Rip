"""Adapt the installed JellyPlex workers without starting another copy."""
import json, os, runpy, shutil, subprocess, sys, time
from pathlib import Path

bin_dir = Path.home()/'.local/bin'
automatic = bin_dir/'makemkv-automatic'
mode = runpy.run_path(str(bin_dir/'makemkv_mode.py'))
action, *args = sys.argv[1:]

def drives():
    monitor = runpy.run_path(str(Path.home()/'Work/jellyplex/monitor.py'))
    app = monitor['automatic']
    workers = list(monitor['processes']('makemkv-automatic'))
    running = any(b'--watch' not in argv for _, argv in workers)
    background = any(b'MKV_HEADLESS=1' in (proc/'environ').read_bytes().split(b'\0')
                     for proc, argv in workers if b'--watch' not in argv)
    states = {dev:dict(drive=dev, stage='Starting…' if running else 'Stopped')
              for dev in sorted(app['devices']())}
    for proc, argv in workers:
        if b'--watch' not in argv:
            continue
        dev = os.fsdecode(argv[argv.index(b'--watch')+1])
        if dev not in states:
            continue
        try:
            env = (proc/'environ').read_bytes().split(b'\0')
            panel = next(x[10:] for x in env if x.startswith(b'MKV_PANEL='))
            state = json.loads(Path(os.fsdecode(panel)).read_text())
            states[dev].update(state)
            if state.get('stage') == 'Ripping':
                written = sum(f.stat().st_size for f in Path(state['work']).glob('*.mkv'))
                states[dev]['written'] = written
                states[dev]['elapsed'] = time.monotonic()-state['start']
        except (StopIteration, OSError, ValueError, KeyError):
            continue
    results = Path('/run/jellyplex/results.json')
    idle = all(row['stage'] in ('Waiting for disc','Waiting for next disc') for row in states.values())
    return dict(running=running, canStop=background and idle, drives=list(states.values()), mode=mode['read'](),
                rerip=mode['read_rerip'](), free=shutil.disk_usage(app['ROOT']).free,
                history=json.loads(results.read_text())[1][-6:][::-1] if results.exists() else [])

if action == 'status':
    print(json.dumps(drives()))
elif action == 'queue':
    progress = runpy.run_path(str(bin_dir/'makemkv-progress'))
    progress['draw']()
    print(json.dumps(progress['render'].__globals__['gui_status']))
elif action == 'mode':
    mode['save'](args[0])
elif action == 'rerip':
    mode['save_rerip'](args[0])
elif action == 'rescue':
    if not mode['rescue_state'](*args):
        sys.exit('This request has expired or was already answered.')
elif action == 'destination':
    subprocess.run([bin_dir/'makemkv-destination'], input=args[0]+'\n',
                   text=True, stdout=subprocess.DEVNULL, check=True)
elif action == 'transfer':
    subprocess.run(['systemctl','--user','start','--no-block','makemkv-transfer.service'],check=True)
elif action == 'stop':
    if not drives()['canStop']:
        sys.exit('Wait for all drives to become idle.')
    subprocess.run(['systemctl','--user','stop','discport-ripper.service'],check=True)
elif action == 'start':
    if not drives()['running']:
        subprocess.run(['systemd-run','--user','--collect','--unit=discport-ripper',
                        '--setenv=MKV_HEADLESS=1',automatic],check=True)
else:
    sys.exit('Unknown action')
