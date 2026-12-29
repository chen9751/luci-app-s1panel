from pathlib import Path
from hashlib import sha256
from subprocess import check_output
import json
import sys

exe = sys.argv[1]
def render(code,day,temp):
    frame = check_output([exe,str(code),str(day),str(temp)])
    assert len(frame)==108800
    return frame

for row in Path('build/checks.txt').read_text().splitlines():
    code,day,temp,digest = row.split()
    assert sha256(render(code,day,temp)).hexdigest()==digest,row

for code in json.loads(Path('assets/weather.json').read_text()):
    for day in (0,1):
        assert any(render(code,day,0)[:54400])
for t in range(-99,100):
    raw = render(-1,0,t)
    assert not any(raw[:54400])
    bottom = raw[54400:]
    assert any(bottom)
    for start in range(0,len(bottom),340):
        assert not any(bottom[start:start+12]+bottom[start+328:start+340])
print('C frames matched previews. All 58 weather combinations and 199 temperatures passed.')
