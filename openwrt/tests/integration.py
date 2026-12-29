"""Native integration test. Use an isolated status directory and a delayed HTTP fixture."""
from pathlib import Path
import json, subprocess, time, os

subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                '-fno-sanitize-recover=all','-Ibuild','-Is1panel/src','tests/layout.c','s1panel/src/ui.c',
                '-o','build/layout-test'],check=True)
subprocess.run(['build/layout-test'],check=True)
build=Path('build').resolve()
curl=build/'fixture'
curl.write_text("""#!/bin/sh
sleep 2
printf '{"current":{"time":%s,"is_day":1,"weather_code":0,"temperature_2m":25.5}}\\n200' "$(date +%s)"
""")
curl.chmod(0o755)
src=Path('s1panel/service/daemon.c').read_text()
src=src.replace('/usr/bin/curl',str(curl)).replace('/var/run/s1panel',str(build))
src=src.replace('60000LL*period','100LL+0LL*period')
(build/'isolated.c').write_text(src)
subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-Ibuild','-Is1panel/src',
                '-Is1panel/service','-I/usr/include/libusb-1.0','build/isolated.c',
                's1panel/service/weather.c','s1panel/src/lcd.c','s1panel/src/ui.c',
                'tests/mock_panel.c','-ljson-c','-lusb-1.0','-o','build/integration'],check=True)
payload=json.dumps(dict(current=dict(time=int(time.time()),is_day=1,weather_code=2,temperature_2m=20.2)))
assert 'temp=20 code=2 day=1' in subprocess.check_output(['build/integration','--check'],input=payload,text=True)
assert subprocess.run(['build/integration','--check'],input='{}',text=True).returncode==1
peek=subprocess.Popen(['build/integration','--preview'],stdout=subprocess.PIPE,text=True)
time.sleep(1)
peek.terminate()
assert peek.communicate(timeout=5)[0].splitlines().count('frame')==2 and peek.returncode==0
proc=subprocess.Popen(['build/integration','25.04','102.71'],env=dict(os.environ,S1_partial='0'),stdout=subprocess.PIPE,text=True)
try:
    end=time.monotonic()+12
    first=0
    while time.monotonic()<end:
        time.sleep(.1)
        status=build/'status.json'
        if not status.exists(): continue
        info=json.loads(status.read_text())
        if not info['valid']: continue
        assert info['temp']==26 and info['usb']=='ok'
        if first and info['success']>first: break
        first=info['success']
    else: raise RuntimeError('Two weather requests did not complete')
    assert info['full']==2 and info['partial']==0
finally:
    proc.terminate()
    trace=proc.communicate(timeout=5)[0].splitlines()
assert proc.returncode==0 and trace[:3]==['frame','heartbeat','frame'],trace
assert trace.count('frame')==3 and trace.count('heartbeat')>=2,trace
assert json.loads(status.read_text())['usb']=='stopped'
print('Delayed weather, heartbeat, duplicate suppression and clear on stop passed',trace)

def wait_for(test, timeout=7):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        time.sleep(.1)
        info=json.loads(status.read_text())
        if test(info): return info
    raise RuntimeError(info)
proc=subprocess.Popen(['build/integration','25.04','102.71'],stdout=subprocess.PIPE,text=True)
try:
    info=wait_for(lambda s:s['partial']==1 and s['valid'])
    assert info['full']==1
    (build/'request').write_text('demo')
    wait_for(lambda s:s['demo'] and s['partial']==2)
    for scene in [2,3,4,5,6,1]:
        (build/'request').write_text(f'demo:{scene},100,-15,30,110,15,-30,10,100,-10')
        info=wait_for(lambda s:s['demo']==scene)
        assert info['temp']==26 and info['valid']
    (build/'request').write_text('redraw')
    wait_for(lambda s:not s['demo'] and s['full']==2 and s['valid'] and s['temp']==26)
finally:
    proc.terminate()
    proc.communicate(timeout=5)
print('Partial updates, manual preview and forced redraw passed')

proc=subprocess.Popen(['build/integration','25.04','102.71'],env=dict(os.environ,FAIL_PARTIAL='1'),stdout=subprocess.PIPE,text=True)
try:
    info=wait_for(lambda s:s['fallback'] and s['usb']=='ok' and s['valid'])
    assert info['full']==2 and info['partial']==0 and info['recoveries']==1
finally:
    proc.terminate()
    proc.communicate(timeout=5)
print('Simulated partial timeout, reconnect and full recovery passed')
