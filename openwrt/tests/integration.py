"""Native integration test. Use an isolated status directory and a delayed HTTP fixture."""
from pathlib import Path
import json, subprocess, time

build=Path('build').resolve()
curl=build/'fixture'
curl.write_text("""#!/bin/sh
sleep 2
printf '{"current":{"time":%s,"is_day":1,"weather_code":0,"temperature_2m":25.5}}\\n200' "$(date +%s)"
""")
curl.chmod(0o755)
src=Path('s1panel/service/daemon.c').read_text()
src=src.replace('/usr/bin/curl',str(curl)).replace('/var/run/s1panel',str(build))
src=src.replace('1000LL*interval(failures)','100LL')
(build/'isolated.c').write_text(src)
subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-Ibuild','-Is1panel/src',
                '-Is1panel/service','-I/usr/include/libusb-1.0','build/isolated.c',
                's1panel/service/weather.c','s1panel/src/lcd.c','s1panel/src/ui.c',
                'tests/mock_panel.c','-ljson-c','-lusb-1.0','-o','build/integration'],check=True)
proc=subprocess.Popen(['build/integration','25.04','102.71'],stdout=subprocess.PIPE,text=True)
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
finally:
    proc.terminate()
    trace=proc.communicate(timeout=5)[0].splitlines()
assert proc.returncode==0 and trace[:3]==['frame','heartbeat','frame'],trace
assert trace.count('frame')==3 and trace.count('heartbeat')>=2,trace
assert json.loads(status.read_text())['usb']=='stopped'
print('Delayed weather, heartbeat, duplicate suppression and clear on stop passed',trace)
