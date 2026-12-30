"""Adapt the installed JellyPlex workers without starting another copy."""
import json, os, runpy, shutil, subprocess, sys, time
from pathlib import Path

base = Path('/opt/jellyplex')
if (base/'monitor.py').is_file():
    bin_dir = base/'bin'
else:
    base = Path.home()/'Work/jellyplex'
    bin_dir = Path.home()/'.local/bin'
if not (bin_dir/'makemkv-automatic').is_file():
    sys.exit('Install JellyPlex first: github.com/briannewbold/JellyPlex')
automatic = bin_dir/'makemkv-automatic'
mode = runpy.run_path(str(bin_dir/'makemkv_mode.py'))
action, *args = sys.argv[1:]

def live_iso(app, proc, dev):
    # Workers already imaging at upgrade time only publish the stage.
    if 'iso_progress' not in app:
        return {}
    try:
        children = (proc/'task'/proc.name/'children').read_text().split()
        for pid in children:
            args = (proc.parent/pid/'cmdline').read_bytes().rstrip(b'\0').split(b'\0')
            if len(args) >= 4 and args[0] == b'ddrescue' and args[-3] == os.fsencode(dev):
                size = int(Path('/sys/class/block', Path(dev).name, 'size').read_text()) * 512
                return app['iso_progress'](Path(os.fsdecode(args[-1])), size, b'-r2' in args)
    except (OSError, ValueError):
        pass
    return {}

def drives():
    monitor = runpy.run_path(str(base/'monitor.py'))
    app = monitor['automatic']
    workers = list(monitor['processes']('makemkv-automatic'))
    running = any(b'--watch' not in argv for _, argv in workers)
    background = False
    for proc, argv in workers:
        if b'--watch' not in argv:
            try:
                background |= b'MKV_HEADLESS=1' in (proc/'environ').read_bytes().split(b'\0')
            except OSError:
                continue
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
            if state.get('stage') == 'Recovering disc' and not state.get('isoTotal'):
                states[dev].update(live_iso(app, proc, dev))
            if state.get('stage') == 'Ripping':
                written = sum(f.stat().st_size for f in Path(state['work']).glob('*.mkv'))
                states[dev]['written'] = written
                states[dev]['elapsed'] = time.monotonic()-state['start']
        except (StopIteration, OSError, ValueError, KeyError):
            continue
    # The monitor samples jobs already imaging when the worker is upgraded.
    try:
        stamp, rates = json.loads(Path('/run/jellyplex/iso-rates.json').read_text())
        if 0 <= time.monotonic() - stamp < 10:
            for dev, (size, rate) in rates.items():
                row = states.get(dev, {})
                if row.get('stage') == 'Recovering disc' and size == row.get('isoTotal'):
                    row.setdefault('isoRate', rate)
    except (OSError, ValueError, TypeError, AttributeError):
        pass
    results = Path('/run/jellyplex/results.json')
    idle = all(row['stage'] in ('Waiting for disc','Waiting for next disc') for row in states.values())
    touch = (base/'touch.html').is_file() and not Path('/etc/jellyplex/touch-disabled').is_file()
    paused = touch and Path('/var/lib/jellyplex/automatic-paused').is_file()
    urls = mode['dashboard_urls']() if 'dashboard_urls' in mode else ['https://localhost:8443/']
    return dict(dashboardUrls=urls, touch=touch, paused=paused, running=running, canStop=background and idle, drives=list(states.values()), mode=mode['read'](),
                recovery=mode['read_recovery'](), rerip=mode['read_rerip'](), free=shutil.disk_usage(app['ROOT']).free,
                history=json.loads(results.read_text())[1][-6:][::-1] if results.exists() else [])

if action == 'status':
    print(json.dumps(drives()))
elif action == 'queue':
    progress = runpy.run_path(str(bin_dir/'makemkv-progress'))
    progress['draw']()
    status = progress['render'].__globals__['gui_status']
    status['choices'] = [dict(key=key, title=value[0]) for key,value in progress['cfg']['choices'].items()]
    print(json.dumps(status))
elif action == 'mode':
    mode['save'](args[0])
elif action == 'rerip':
    mode['save_rerip'](args[0])
elif action == 'recovery':
    mode['save_recovery'](*args)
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
