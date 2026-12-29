# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import validate_cdc as v
from protocol import parse_state, pack_record, parse_export
from dataclasses import replace

raw = next(x for x in Path(__file__).with_name('test_states.txt').read_text().splitlines() if x.startswith('PCSTATE 3'))
s = replace(parse_state(raw),run=0,bench=0,pending=0,epoch=42)
class Fake:
    def __init__(self):
        self.s = s
        self.payload = b'RR02'+bytes(236)
        self.calls = 0
    def request(self, cmd, prefix, timeout=2):
        if cmd.startswith('@PCLIST '):
            p=int(cmd.split()[1]);return 'PCLIST '+str(p)+'|1|'+'|'.join(('46414354' if p<4 else '') for i in range(8))
        if cmd=='@PCEXPORT':return 'PCEXPORT OK 0 54455354 '+self.payload.hex()
        if cmd=='@PCSTATS':return 'PC STATS MOCK'
        if cmd.startswith('@PCMIX '):
            _,epoch,setup,target,value=cmd.split();epoch,setup,target,value=map(int,(epoch,setup,target,value))
            if epoch!=self.s.epoch:return 'PCMIX REFUSED RECALL'
            assert setup==self.s.setup
            a=list(self.s.levels)
            if target<5:a[target]=value;self.s=replace(self.s,levels=tuple(a))
            else:self.s=replace(self.s,master=value)
            self.calls+=1
            return f'PCMIX OK {target} {value}'
        raise AssertionError(cmd)
v.state=lambda link:link.s
f=Fake();v.check(f);assert not f.calls
v.check(f,True);assert f.calls==12 and v.levels(f.s)==v.levels(s)
f.s=replace(f.s,run=1)
try:v.check(f,True)
except RuntimeError:pass
else:raise AssertionError('running guard')
assert f.calls==12
print('CDC PROBE MOCK PASS read-only, six changed/restored channels, stale recall, running guard')
