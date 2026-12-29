# SPDX-License-Identifier: GPL-3.0-only
"""FIX2 actual Tk UI + serial worker, simulated device including recall generation."""
import sys, time, queue, tkinter as tk
from pathlib import Path
from types import SimpleNamespace
from test_selector import Device, wait
from transport import Link
from studio import Studio
from protocol import parse_state

class MixerDevice(Device):
    def __init__(self,lines):
        super().__init__(lines);self.epoch=42;self.values=[40,50,60,70,80,70];self.mask=0;self.solo=0;self.tag=123;self.playing=1;self.blocked=False;self.mix_requests=[];self.refusals=0
    def write(self,raw):
        cmd=raw.decode().strip()
        if cmd=='@PCSTATE':
            i=self.active;p=self.frames[i if i<32 else 6].split('|');self.seq+=1
            p[1]=str(self.seq);p[2]=str(self.tag);p[3]=str(i);p[6]=str(self.playing)
            p[12]=(self.user.get(i,'USER') if i>=32 else parse_state(self.frames[i]).name).encode().hex()
            p[13]=str(self.values[5]);p[14]=str(self.mask);p[15]=str(self.solo);p[16:21]=map(str,self.values[:5]);p[-1]=str(self.epoch)
            r='|'.join(p)
        elif cmd.startswith('@PCMIX '):
            ep,setup,target,value=map(int,cmd.split()[1:]);self.mix_requests.append((ep,setup,target,value,time.monotonic()))
            reason='STORAGE' if self.blocked else 'PROGRAM' if setup!=self.active else 'RECALL' if ep!=self.epoch else None
            if reason:
                self.refusals+=1;r='PCMIX REFUSED '+reason
            else:
                if target<6:self.values[target]=value
                elif 16<=target<=20:self.mask=(self.mask|(1<<(target-16))) if value else (self.mask&~(1<<(target-16)))
                elif 24<=target<=28:self.solo=(1<<(target-24)) if value else self.solo&~(1<<(target-24))
                elif target==32:self.mask=self.solo=0
                else:raise AssertionError(target)
                self.tag+=1;r=f'PCMIX OK {target} {value}'
        else:
            if cmd.startswith(('@LOAD ','@USER ')):self.epoch+=1
            return super().write(raw)
        self.log.append(cmd);self.buf.extend((r+'\r\n').encode());return len(raw)

def main(path):
    lines=Path(path).read_text().splitlines();device=MixerDevice(lines)
    # Mailbox: 60,000 input events bounded to exactly six pending absolute levels.
    q=queue.Queue();link=Link('TEST',q);link.ser=device
    for n in range(10000):
        for i in range(6):link.submit_mix(42,9,i,n%101)
    assert len(link.mix_pending)==6
    for i in range(6):
        request=link.pop_mix();assert request[:4]==(42,9,i,9999%101);link.execute_mix(request)
    assert not link.has_mix() and device.values==[9999%101]*6
    assert len(device.mix_requests)==6
    # Verify stale/rejected gestures never retried, pending burst discarded.
    link.submit_mix(42,9,0,9);link.submit_mix(42,9,1,7);device.epoch=43
    old=device.values[:];link.execute_mix(link.pop_mix());assert device.values==old and not link.has_mix() and device.refusals==1
    print('MIX MAILBOX PASS 60000 updates coalesced to 6 latest values; stale generation refused, no replay')
    # Tk UI, real worker and fake fragmented CDC data. Running with changing full context tags.
    root=tk.Tk();app=Studio(root);device=MixerDevice(lines)
    app.link=Link('TEST',app.events,serial_factory=lambda *a,**kw:device);link=app.link;link.start()
    wait(root,lambda:app.connected and app.state and app.state.epoch==42 and len(app.user_pages)==16)
    app.show('Mixer');root.update();assert app.state.run
    for i in range(6):
        h=app.faders[i].winfo_height();start=len(device.mix_requests)
        app.begin_fader(i,SimpleNamespace(y=h-14));wait(root,lambda:len(device.mix_requests)>start and device.values[i]==0)
        for y in range(h-20,13,-2):app.drag_fader(i,SimpleNamespace(y=y))
        wait(root,lambda:device.values[i]>=95)
        assert i in app.slider_drag and len(device.mix_requests)>start+1
        app.release_fader(i,SimpleNamespace(y=14));wait(root,lambda:device.values[i]==100 and not app.mix_wait and app.fader_values[i]==100)
    assert device.refusals==0
    # External value update is reflected when not dragging.
    device.values[2]=27;device.tag+=1;wait(root,lambda:app.fader_values[2]==27)
    # Switches use explicit values, not legacy toggles.
    app.mix_toggle(0,False);wait(root,lambda:not app.busy and app.state.mute==1)
    app.mix_toggle(2,True);wait(root,lambda:not app.busy and app.state.solo==4)
    app.edit(12,32);wait(root,lambda:not app.busy and not app.state.mute and not app.state.solo)
    # Same-slot recall invalidates a gesture before its physical release.
    h=app.faders[1].winfo_height();app.begin_fader(1,SimpleNamespace(y=h-14));wait(root,lambda:device.values[1]==0)
    device.epoch+=1;device.values[1]=55;wait(root,lambda:app.state.epoch==43 and not app.slider_drag and app.fader_values[1]==55)
    n=len(device.mix_requests);app.release_fader(1,SimpleNamespace(y=14));root.update();time.sleep(.12);root.update();assert len(device.mix_requests)==n and device.values[1]==55
    # Explicit rejection shows firmware reason and cancels the gesture.
    device.blocked=True;app.begin_fader(0,SimpleNamespace(y=h-14));wait(root,lambda:'PCMIX REFUSED STORAGE' in app.foot.cget('text') and not app.slider_drag)
    n=len(device.mix_requests);app.release_fader(0,SimpleNamespace(y=14));root.update();time.sleep(.1);root.update();assert len(device.mix_requests)==n
    device.blocked=False
    # No stale writes on disconnect.
    link.close();wait(root,lambda:not app.connected);link.join(2);root.destroy()
    print('MIX GUI PASS six live faders during playback, exact final values, hardware readback, changing full tags, mute/solo/all, same-slot recall cancellation, SD rejection, disconnect')

if __name__=='__main__':main(sys.argv[1])
