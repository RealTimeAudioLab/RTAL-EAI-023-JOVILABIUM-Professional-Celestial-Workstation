# SPDX-License-Identifier: GPL-3.0-only
"""FIX1 selector regression against native engine snapshots and simulated USB CDC."""
import sys, time, tkinter as tk
from pathlib import Path
from dataclasses import replace
from studio import Studio, FACTORY
from protocol import parse_state
from transport import Link
from test_studio import FakeSerial

class Device(FakeSerial):
    def __init__(self,lines):
        super().__init__(lines[0]);self.frames={parse_state(l).setup:l for l in lines};self.active=9;self.seq=0;self.user={32:'MY OPEN WATER',39:'NIGHT | TEST',159:'LAST USER'};self.online=True;self.refuse=False
    def write(self,raw):
        cmd=raw.decode().strip();r=None
        if cmd=='@PCSTATE':
            i=self.active;p=self.frames[i if i<32 else 6].split('|');self.seq+=1;p[1]=str(self.seq);p[3]=str(i);p[12]=(FACTORY[i] if i<32 else self.user.get(i,'UNKNOWN')).encode().hex();p[6]='0';r='|'.join(p)
        elif cmd.startswith('@PCLIST '):
            page=int(cmd.split()[1]);r=f'PCLIST {page}|{int(self.online)}|'+'|'.join((FACTORY[i] if i<32 else self.user.get(i,'') if self.online else '').encode().hex() for i in range(page*8,page*8+8))
        elif cmd.startswith(('@LOAD ','@USER ')):
            i=int(cmd.split()[1])+(32 if cmd.startswith('@USER ') else 0)
            if self.refuse:r='LIB BUSY/INVALID'
            elif i>=32 and i not in self.user:r=f'LIB EMPTY U{i-32:03d}'
            else:
                self.active=i;r=f'LIB LOAD P{i:02d} {FACTORY[i]}' if i<32 else f'LIB LOAD U{i-32:03d} {self.user[i]}'
            # Include an unrelated asynchronous LIB line before the actual response.
            r='LIB ACTIVE=9 ONLINE=1\r\n'+r
        if r is None:return super().write(raw)
        self.log.append(cmd);self.buf.extend((r+'\r\n').encode());return len(raw)

def wait(root,predicate,timeout=12):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        root.update()
        if predicate():return
        time.sleep(.015)
    raise AssertionError('condition timeout')

def main(path):
    lines=Path(path).read_text().splitlines();root=tk.Tk();app=Studio(root);device=Device(lines)
    app.link=Link('TEST',app.events,serial_factory=lambda *a,**kw:device);link=app.link;link.start()
    wait(root,lambda:app.connected and app.active_setup==9 and len(app.user_pages)==16)
    assert app.bank.get()=='FACTORY' and app.program_choice.get()=='P09  BLUE ATMOSPHERE'
    assert set(int(x.split()[1]) for x in device.log if x.startswith('@PCLIST '))==set(range(20))
    print('SELECTOR PASS automatic 20-page catalog scan + P09 hardware readback')
    def choose(i):
        app.program_combo.current(app.program_ids.index(i));app.program_combo.event_generate('<<ComboboxSelected>>');wait(root,lambda:not app.busy and app.active_setup==i)
    for w in ['Editor','Mixer','Library','MIDI','Diagnostics']:
        app.show(w);root.update_idletasks();assert app.program_combo.winfo_ismapped();choose((app.active_setup+1)%32)
    choose(31);app.next_program.invoke();wait(root,lambda:not app.busy and app.active_setup==0);app.prev_program.invoke();wait(root,lambda:not app.busy and app.active_setup==31)
    print('SELECTOR PASS direct recall from all 5 workspaces, factory wrap P31/P00')
    count=len([x for x in device.log if x.startswith(('@LOAD ','@USER '))]);app.bank_combo.current(1);app.bank_combo.event_generate('<<ComboboxSelected>>');root.update();time.sleep(.4);root.update()
    assert app.bank.get()=='USER' and app.program_ids==[32,39,159] and app.active_setup==31
    assert len([x for x in device.log if x.startswith(('@LOAD ','@USER '))])==count
    app.next_program.invoke();wait(root,lambda:not app.busy and app.active_setup==32);app.next_program.invoke();wait(root,lambda:not app.busy and app.active_setup==39);app.prev_program.invoke();wait(root,lambda:not app.busy and app.active_setup==32);app.prev_program.invoke();wait(root,lambda:not app.busy and app.active_setup==159);choose(39)
    assert '@USER 7' in device.log and '@USER 127' in device.log
    print('SELECTOR PASS USER browsing without recall, sparse slots U000/U007/U127, wrap and direct load')
    device.active=6;wait(root,lambda:app.active_setup==6);assert app.bank.get()=='FACTORY' and app.program_choice.get()=='P06  OPEN WATER'
    device.active=159;wait(root,lambda:app.active_setup==159);assert app.bank.get()=='USER' and app.program_choice.get()=='U127  LAST USER'
    print('SELECTOR PASS external TFT/MIDI program and bank change follows snapshot')
    device.refuse=True;app.prev_program.invoke();wait(root,lambda:not app.busy and 'LIB BUSY/INVALID' in app.foot.cget('text'));assert app.active_setup==159 and app.program_choice.get()=='U127  LAST USER';device.refuse=False
    device.user.pop(39);app.refresh_program.invoke();wait(root,lambda:not app.busy and len(app.user_pages)==16 and 39 not in app.program_ids)
    assert app.program_ids==[32,159]
    device.active=0;wait(root,lambda:app.active_setup==0);device.online=False;app.refresh_program.invoke();wait(root,lambda:not app.busy and not app.sd and len(app.user_pages)==16);app.bank.set('USER');app.bank_changed();assert not app.program_ids and app.program_combo.instate(['disabled']);assert str(app.next_program.cget('state'))=='disabled'
    print('SELECTOR PASS refused recall preserves actual selection; refresh removes deleted slot; offline SD blocks USER')
    # Full catalog and online-but-empty are distinct from an absent SD card.
    for p in range(4,20):app.receive_library(p,True,[f'USER {i-32:03d}' for i in range(p*8,p*8+8)])
    assert app.program_ids==list(range(32,160))
    for p in range(4,20):app.receive_library(p,True,['']*8)
    assert not app.program_ids and app.program_choice.get()=='No saved programs'
    print('SELECTOR PASS full 128-slot USER catalog and empty online library')

    # Busy, bench, pending and stale snapshots must prevent new program writes.
    app.bank.set('FACTORY');app.bank_changed();s=app.state
    for flag in ('bench','pending'):
        app.update_state(replace(s,**{flag:1}));assert app.program_combo.instate(['disabled']);app.update_state(s)
    app.laststate=time.monotonic()-4;app.refresh_selector();assert app.program_combo.instate(['disabled']);app.laststate=time.monotonic();app.refresh_selector()
    app.busy=True;app.refresh_selector();assert app.program_combo.instate(['disabled']);app.busy=False
    app.link.close();wait(root,lambda:not app.connected);assert app.state is None and app.program_combo.instate(['disabled']) and not app.user_pages
    link.join(2);root.destroy()
    print('SELECTOR PASS busy/bench/pending/stale/disconnect guards; no stale USER cache')
    if '--screenshot' in sys.argv:
        from PIL import ImageGrab
        root=tk.Tk();app=Studio(root);app.connected=True;app.link=object();app.conn_button.configure(text='DISCONNECT');app.laststate=time.monotonic();app.sd=True;app.user_pages=set(range(4,20));app.names.update({32:'MY OPEN WATER',39:'NIGHT | TEST',159:'LAST USER'});s=next(parse_state(l) for l in lines if parse_state(l).setup==6 and parse_state(l).page==9);app.update_state(s);app.foot.configure(text='GUI test • native engine data + simulated connection, not real COM hardware');root.update()
        # Do not let test connection object receive a close call.
        for w,fn in [('Editor','JOVILABIUM_STUDIO_V0_8A_FIX1_EDITOR.png'),('Mixer','JOVILABIUM_STUDIO_V0_8A_FIX1_MIXER.png')]:
            app.show(w);root.update();x,y=root.winfo_rootx(),root.winfo_rooty();ImageGrab.grab(bbox=(x,y,x+root.winfo_width(),y+root.winfo_height())).save('/mnt/data/'+fn)
        root.destroy()
if __name__=='__main__':main(sys.argv[1])
