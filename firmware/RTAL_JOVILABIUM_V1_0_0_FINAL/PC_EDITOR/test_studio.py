# SPDX-License-Identifier: GPL-3.0-only
import sys, queue, time, zlib, tempfile
from pathlib import Path
from protocol import *
from transport import Link

class FakeSerial:
    def __init__(self,state):self.state=state;self.buf=bytearray();self.payload=bytearray();self.log=[];self.crc=0;self.slot=0;self.saved=False;self.closed=False
    @property
    def in_waiting(self):return min(11,len(self.buf))
    def read(self,n):
        if not self.buf: time.sleep(.002);return b''
        data=bytes(self.buf[:n]);del self.buf[:n];return data
    def write(self,raw):
        cmd=raw.decode().strip();self.log.append(cmd);p=cmd.split(' ');r=''
        if cmd=='@PCSTATE':r=self.state
        elif cmd.startswith(('@PCEDIT ','@PCEDIT2 ')):r='PCEDIT OK'
        elif cmd.startswith('@PCLIST '):r=f'PCLIST {p[1]}|1|'+('|'.join(['54455354']+['']*7))
        elif cmd.startswith('@PCEXPORT'):r='PCEXPORT OK 0 54455354 '+(b'RR02'+bytes(236)).hex()
        elif cmd.startswith('@PCPUT '):self.slot=int(p[1]);self.crc=int(p[2]);self.payload.clear();r='PCPUT OK'
        elif cmd.startswith('@PCCHUNK '):assert int(p[1])==len(self.payload);self.payload.extend(bytes.fromhex(p[2]));r=f'PCCHUNK OK {len(self.payload)}'
        elif cmd=='@PCCOMMIT':assert len(self.payload)==240 and zlib.crc32(self.payload)==self.crc;self.saved=True;r=f'PCCOMMIT PENDING U{self.slot:03d}'
        elif cmd=='@LIBSTATS':r='LIB ACTIVE=0 ONLINE=1 USERS=1 BUSY=0 STATUS=2 BANK_DIN=0'
        elif cmd=='@PCABORT':r='PCABORT OK'
        else:r='OK'
        self.buf.extend(('UNSOLICITED LOG\r\n'+r+'\r\n').encode());return len(raw)
    def close(self):self.closed=True

def main(path):
    lines=Path(path).read_text().splitlines();states=list(map(parse_state,lines));assert len(states)==384 and {(s.setup,s.page) for s in states}=={(i,j) for i in range(32) for j in range(12)}
    for s in states:
        assert len(s.cards)==8 and len(s.labels)==16 and len(s.peaks)==6 and s.tag and 40<=s.bpm<=240
    print('PC STATE PASS 384 actual engine snapshots, all 32 setups / 12 pages, 3072 cards, 6144 grid labels')
    raw=b'RR02'+bytes(range(236));name='WATER | TEST = #';blob=pack_record(127,name,raw);assert unpack_record(blob)==(127,name,raw)
    for i in range(284):
        bad=bytearray(blob);bad[i]^=1
        try:unpack_record(bad);raise AssertionError('CRC accepted mutation')
        except ValueError:pass
    print('PC FILE PASS JVL1 roundtrip, 284 single-byte corruptions rejected')
    fake=FakeSerial(lines[0]);events=queue.Queue();link=Link('TEST',events);link.ser=fake
    link.poll();link.execute(('edit','@PCEDIT 123 0 9 2 1'));link.execute(('list',[0,19]));link.execute(('export','@PCEXPORT','ignored'));link.execute(('import',127,name,raw));assert fake.saved and fake.payload==raw
    assert any(e[0]=='export' for e in list(events.queue));assert len([c for c in fake.log if c.startswith('@PCCHUNK')])==8
    print('PC TRANSPORT PASS fragmented serial lines, unsolicited logs, edit ACK, library page, export, 8 chunks + SD status verification (mock)')
    # Corrupted ACK must abort rather than blindly continue.
    orig=fake.write
    def broken(data):
        if data.startswith(b'@PCCHUNK'):fake.buf.extend(b'PCCHUNK ERROR\n');return len(data)
        return orig(data)
    fake.write=broken
    try:link.execute(('import',126,'ABORT TEST',raw));raise AssertionError('bad ACK accepted')
    except RuntimeError:assert '@PCABORT' in fake.log
    print('PC TRANSPORT PASS chunk failure sends abort')
    if '--gui' in sys.argv:
        import tkinter as tk
        from studio import Studio
        root=tk.Tk();app=Studio(root,True);root.update()
        for s in states:app.update_state(s);root.update_idletasks()
        for w in ['Mixer','Library','MIDI','Diagnostics','Editor']:app.show(w);root.update_idletasks()
        state=next(s for s in states if s.setup==6 and s.page==9);app.update_state(state);app.foot.configure(text='OFFLINE PREVIEW • native engine data, no hardware connection');root.update();root.after(50,root.quit);root.mainloop()
        print('PC TK GUI PASS 384 state updates, 5 workspaces, real Tk widget construction (offline)')
        if '--screenshot' in sys.argv:
            from PIL import ImageGrab
            root.update();x,y=root.winfo_rootx(),root.winfo_rooty();ImageGrab.grab(bbox=(x,y,x+root.winfo_width(),y+root.winfo_height())).save('/mnt/data/JOVILABIUM_V0_8A_PC_STUDIO_PREVIEW.png')
            app.show('Mixer');root.update();ImageGrab.grab(bbox=(x,y,x+root.winfo_width(),y+root.winfo_height())).save('/mnt/data/JOVILABIUM_V0_8A_PC_MIXER_PREVIEW.png')
        root.destroy()
if __name__=='__main__':main(sys.argv[1])
