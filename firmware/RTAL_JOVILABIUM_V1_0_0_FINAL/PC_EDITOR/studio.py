# SPDX-License-Identifier: GPL-3.0-only
"""RTAL JOVILABIUM Studio V1.0.0 FINAL — USB CDC hardware editor."""
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, simpledialog
import queue, time, sys
from pathlib import Path
from protocol import unpack_record, valid_name, parse_state
from transport import Link

BG='#101820'; PANEL='#202d38'; PANEL2='#293b48'; TEXT='#e7edf1'; MUTED='#9aabb7'; GOLD='#e5bb72'; TEAL='#46b6ac'; RED='#aa5058'; GREEN='#376c5c'
PAGES=['STRINGS','LEAD','BASS','DRUMS','CHORDS','MIX','ECHO','PARTS','FX SEQ','STEPS','SONG','PLAY']
ORDER=[11,0,1,2,3,5,4,9,10,7,8,6]
PARTS=['LEAD','BASS','STRINGS','DRUMS','FX','MASTER']
FACTORY=['DRIFT','PULSE','AIRGLOW','MAGNET','LASER','HIGH CLOUDS','OPEN WATER','EVENING HORIZON','NIGHT TRANSIT','BLUE ATMOSPHERE','NEON','DAWN','TEMPLE','ICE','WIDE SKY','CELESTIAL DAWN','ORBITAL MOTION','SILENT PLANET','CRYSTAL RAIN','NEBULA DREAMS','GRAVITY WAVES','LUNAR ECHOES','SOLAR WINDS','DEEP SPACE','COSMIC GARDEN','ELECTRIC HORIZON','DISTANT SIGNALS','SATURN RINGS','INTERSTELLAR','AURORA BOREALIS','ETERNAL ORBIT','BLANK']

class Studio:
    def __init__(self,root,preview=False):
        self.root=root; self.preview=preview;self.link=None;self.events=queue.Queue();self.state=None;self.busy=False;self.connected=False;self.laststate=0;self.last_seq=None;self.signature=None;self.shift=tk.BooleanVar(value=False);self.step=tk.IntVar(value=1);self.workspace='Editor';self.names={i:n for i,n in enumerate(FACTORY)};self.sd=False;self.controls=[];self.log_lines=[];self.page_buttons={};self.slider_drag=set();self.drag_context={};self.mix_wait={};self.port=tk.StringVar(value='AUTO');self.bank=tk.StringVar(value='FACTORY');self.program_choice=tk.StringVar();self.program_ids=[];self.user_pages=set();self.active_setup=None;self.selector_signature=None
        root.title('RealTimeAudioLab | JOVILABIUM Studio V1.0.0 FINAL');root.geometry('1180x840');root.minsize(1080,800);root.configure(bg=BG);root.protocol('WM_DELETE_WINDOW',self.close)
        root.option_add('*Font',('Segoe UI',11)); style=ttk.Style(root);style.theme_use('clam');style.configure('TCombobox',fieldbackground=PANEL2,background=PANEL2,foreground=TEXT,arrowcolor=GOLD);style.configure('Treeview',background=PANEL,fieldbackground=PANEL,foreground=TEXT,rowheight=27);style.configure('Treeview.Heading',background=PANEL2,foreground=GOLD);style.map('Treeview',background=[('selected','#53604d')]);
        # Tk's clam default uses a light readonly field; explicitly keep dark CELESTIAL contrast.
        style.map('TCombobox',fieldbackground=[('disabled',BG),('readonly',PANEL2)],foreground=[('disabled',MUTED),('readonly',TEXT)],selectbackground=[('readonly',PANEL2)],selectforeground=[('readonly',TEXT)])
        root.option_add('*TCombobox*Listbox.background',PANEL2);root.option_add('*TCombobox*Listbox.foreground',TEXT);root.option_add('*TCombobox*Listbox.selectBackground',GOLD);root.option_add('*TCombobox*Listbox.selectForeground',BG)
        top=self.frame(root,BG);top.pack(fill='x',padx=20,pady=(15,5));logo=self.frame(top,BG);logo.pack(side='left');self.label(logo,'RealTimeAudioLab',10,MUTED).pack(anchor='w');self.label(logo,'JOVILABIUM  ◉',25,GOLD,True).pack(anchor='w');self.label(top,'SOUND DESIGN STUDIO   /   V1.0.0 FINAL',12,MUTED).pack(side='left',padx=20)
        con=self.frame(top,BG);con.pack(side='right');self.combo=ttk.Combobox(con,textvariable=self.port,width=12,values=['AUTO']);self.combo.pack(side='left',padx=4);self.button(con,'SCAN',self.scan).pack(side='left',padx=3);self.conn_button=self.button(con,'CONNECT',self.connect,GREEN);self.conn_button.pack(side='left',padx=3)
        header=self.frame(root,PANEL);header.pack(fill='x',padx=20,pady=8)
        line=self.frame(header,PANEL);line.pack(fill='x',padx=10,pady=(5,2))
        self.program=self.label(line,'NO DEVICE CONNECTED',17,TEXT,True,PANEL);self.program.pack(side='left',padx=4)
        self.button(line,'PANIC',lambda:self.cmd('@PANIC'),RED).pack(side='right',padx=3)
        self.button(line,'STOP',lambda:self.cmd('@STOP'),RED).pack(side='right',padx=3)
        self.button(line,'START',lambda:self.cmd('@PLAY'),GREEN).pack(side='right',padx=3)
        self.status=self.label(line,'OFFLINE',11,MUTED,True,PANEL);self.status.pack(side='right',padx=12)
        select=self.frame(header,PANEL);select.pack(fill='x',padx=10,pady=(2,7))
        self.label(select,'PROGRAM',10,GOLD,True,PANEL).pack(side='left',padx=(4,8))
        self.prev_program=self.button(select,'◀ PREV',lambda:self.navigate_program(-1));self.prev_program.pack(side='left',padx=(0,4))
        self.bank_combo=ttk.Combobox(select,textvariable=self.bank,values=('FACTORY','USER'),state='readonly',width=10);self.bank_combo.pack(side='left',padx=3);self.bank_combo.bind('<<ComboboxSelected>>',self.bank_changed)
        self.program_combo=ttk.Combobox(select,textvariable=self.program_choice,state='readonly',width=34);self.program_combo.pack(side='left',fill='x',expand=True,padx=3);self.program_combo.bind('<<ComboboxSelected>>',self.select_program)
        self.next_program=self.button(select,'NEXT ▶',lambda:self.navigate_program(1));self.next_program.pack(side='left',padx=4)
        self.refresh_program=self.button(select,'REFRESH',self.refresh_catalog);self.refresh_program.pack(side='left',padx=3)
        self.catalog_status=self.label(select,'OFFLINE',10,MUTED,False,PANEL);self.catalog_status.configure(width=18,anchor='e');self.catalog_status.pack(side='right',padx=4)
        nav=self.frame(root,BG);nav.pack(fill='x',padx=20);self.ws_buttons={}
        for w in ['Editor','Mixer','Library','MIDI','Diagnostics']:
            b=self.button(nav,w.upper(),lambda x=w:self.show(x));b.pack(side='left',fill='x',expand=True,padx=2);self.ws_buttons[w]=b
        self.foot=self.label(root,'Connect USB CDC • close Arduino Serial Monitor first',10,MUTED);self.foot.pack(side='bottom',fill='x',padx=20,pady=(0,8),anchor='w');self.body=self.frame(root,BG);self.body.pack(fill='both',expand=True,padx=20,pady=8);self.show('Editor');self.scan();self.refresh_selector();self.root.after(70,self.drain)
    def frame(self,p,bg=PANEL):return tk.Frame(p,bg=bg)
    def label(self,p,text='',size=11,fg=TEXT,bold=False,bg=BG):return tk.Label(p,text=text,bg=bg,fg=fg,font=('Segoe UI',size,'bold' if bold else 'normal'),anchor='w')
    def button(self,p,text,fn,bg=PANEL2):return tk.Button(p,text=text,command=fn,bg=bg,fg=TEXT,activebackground=GOLD,activeforeground=BG,relief='flat',bd=0,highlightthickness=0,padx=9,pady=4,cursor='hand2',disabledforeground=MUTED)
    def scan(self):
        try:
            from serial.tools import list_ports
            self.combo.configure(values=['AUTO']+[p.device for p in list_ports.comports()])
        except ImportError:self.combo.configure(values=['AUTO'])
    def connect(self):
        if self.link:self.link.close();return
        self.link=Link(self.port.get(),self.events);self.conn_button.configure(text='DISCONNECT');self.link.start();self.foot.configure(text='Opening USB CDC…')
    def close(self):
        if self.link:self.link.close()
        self.root.destroy()
    def send(self,*task):
        if self.preview:return
        if not self.connected or not self.link or self.busy or time.monotonic()-self.laststate>2.5:self.foot.configure(text='Not connected / waiting for fresh hardware state');return
        if task[0]!='mix_control':self.cancel_mix()
        if self.link.submit(*task):self.busy=True;self.foot.configure(text='Working…',fg=MUTED);self.refresh_selector()
    def fresh(self):
        return self.connected and self.link is not None and self.state is not None and time.monotonic()-self.laststate<=2.5
    def program_ready(self):
        return not self.preview and self.fresh() and not self.busy and not self.state.bench and not self.state.pending
    @staticmethod
    def program_label(i,name):
        return (f'P{i:02d}' if i<32 else f'U{i-32:03d}')+'  '+name
    def refresh_selector(self):
        user=self.bank.get()=='USER';ready=self.program_ready();loaded=len(self.user_pages)==16
        ids=[i for i in (range(32,160) if user else range(32)) if self.names.get(i)] if not user or (self.sd and loaded) else []
        choices=tuple(self.program_label(i,self.names[i]) for i in ids)
        # Avoid rebuilding an open dropdown on every PCSTATE poll.
        signature=(tuple(ids),choices)
        if signature!=self.selector_signature:
            self.program_combo.configure(values=choices);self.program_ids=ids;self.selector_signature=signature
        active=self.active_setup
        if active in ids:
            value=choices[ids.index(active)]
        elif user and not loaded:value='Reading USER library…'
        elif user and not self.sd:value='SD offline'
        elif not ids:value='No saved programs'
        else:value='Select a program…'
        if self.program_choice.get()!=value:self.program_choice.set(value)
        # Readonly dropdown remains browsable only when loading is safe.
        self.bank_combo.configure(state='readonly' if self.preview or ready else 'disabled')
        self.program_combo.configure(state='readonly' if ready and ids else 'disabled')
        can_step=ready and bool(ids) and (len(ids)>1 or active not in ids)
        for b in (self.prev_program,self.next_program):b.configure(state='normal' if can_step else 'disabled')
        self.refresh_program.configure(state='normal' if ready else 'disabled')
        text=('PREVIEW' if self.preview else 'OFFLINE' if not self.connected else 'BUSY' if self.busy else 'STALE' if not self.fresh() else 'BENCH' if self.state.bench else f'USER {len(self.user_pages)}/16' if not loaded else f'{sum(bool(self.names.get(i)) for i in range(32,160))} USER • SD' if self.sd else 'SD OFFLINE')
        self.catalog_status.configure(text=text)
    def bank_changed(self,event=None):
        # Choosing a bank only browses it, without recalling anything.
        self.refresh_selector()
    def select_program(self,event=None):
        idx=self.program_combo.current()
        if 0<=idx<len(self.program_ids):self.load_program(self.program_ids[idx])
        else:self.refresh_selector()
    def navigate_program(self,direction):
        if not self.program_ready() or not self.program_ids:return
        ids=self.program_ids
        idx=(ids.index(self.active_setup)+direction)%len(ids) if self.active_setup in ids else (0 if direction>0 else len(ids)-1)
        self.load_program(ids[idx])
    def load_program(self,i):
        if not self.program_ready():self.refresh_selector();return
        if not 0<=i<160 or (i>=32 and (not self.sd or len(self.user_pages)!=16 or not self.names.get(i))):
            self.foot.configure(text='Program unavailable • refresh the USER library',fg=GOLD);self.refresh_selector();return
        # No optimistic update. Firmware's verified snapshot sets active selection.
        if i!=self.active_setup:self.send('program',i)
        self.refresh_selector()
    def refresh_catalog(self):
        if not self.program_ready():return
        self.user_pages.clear();self.send('list',range(20));self.refresh_selector()
    def receive_library(self,p,online,names):
        if not online:
            for i in range(32,160):self.names.pop(i,None)
            if self.sd:self.user_pages.clear()
        elif not self.sd:self.user_pages.clear()
        self.sd=online
        for i,n in enumerate(names):self.names[p*8+i]=n if online or p<4 else ''
        if p>=4:self.user_pages.add(p)
        self.refresh_selector()
        if self.workspace=='Library':self.refresh_tree()
    def cmd(self,cmd):
        if cmd.split()[0] in ('@SAVE','@SAVEAS','@COPY','@RENAME','@DELETE'):self.send('library_write',cmd)
        else:self.send('command',cmd)
    def cancel_mix(self):
        self.slider_drag.clear();self.drag_context.clear();self.mix_wait.clear()
        if self.link and hasattr(self.link,'clear_mix'):self.link.clear_mix()
    def mix_ready(self):
        return not self.preview and self.fresh() and not self.busy and not self.state.bench and bool(self.state.epoch)
    def send_mix(self,id,v,context=None):
        if not self.mix_ready():return
        ctx=(self.state.epoch,self.state.setup)
        if context is not None and context!=ctx:return
        if id>=6:self.send('mix_control',*ctx,id,v);return
        ticket=self.link.submit_mix(*ctx,id,v)
        if ticket is not None and id<6:self.mix_wait[id]=ticket
    def edit(self,kind,id,v=0):
        if kind==12:self.send_mix(id,v);return
        s=self.state
        if s and not s.bench and not s.pending:self.send('edit',f'@PCEDIT2 {s.epoch} {s.tag} {s.setup} {kind} {id} {v}')
    def drain(self):
        try:
            while True:
                typ,*vals=self.events.get_nowait();v=vals[0]
                if typ=='connected':self.connected=True;self.foot.configure(text='Connected • '+v,fg=MUTED);self.refresh_selector()
                elif typ=='disconnected':
                    self.cancel_mix()
                    self.connected=False;self.busy=False;self.link=None;self.last_seq=None;self.state=None;self.active_setup=None;self.sd=False;self.user_pages.clear();self.names={i:n for i,n in enumerate(FACTORY)};self.bank.set('FACTORY');self.conn_button.configure(text='CONNECT');self.status.configure(text='OFFLINE',fg=MUTED);self.program.configure(text='NO DEVICE CONNECTED');self.refresh_selector()
                    if self.workspace=='Library':self.refresh_tree()
                elif typ=='state':
                    if v.seq!=self.last_seq:self.laststate=time.monotonic();self.last_seq=v.seq
                    self.update_state(v)
                elif typ=='finished':self.busy=False;self.refresh_selector()
                elif typ=='mix_result':
                    ticket,target,ok=v
                    if not ok:self.cancel_mix()
                    elif self.mix_wait.get(target)==ticket:self.mix_wait.pop(target,None)
                elif typ=='error':self.foot.configure(text=v,fg=GOLD)
                elif typ=='log':
                    self.log_lines.append(v);self.log_lines=self.log_lines[-400:];self.foot.configure(text=v[:140]) if v.startswith(('PCEDIT ','PCMIX ','PC STATS ','LIB ','SD WRITE','MIDI MAP')) else None
                    if self.workspace=='MIDI' and v.startswith(('MIDI BASE=','MIDI MAP ','MIDI STORAGE','MIDI MAP STORAGE')):self.midi_readback.configure(text='\n'.join(x for x in self.log_lines[-12:] if x.startswith(('MIDI BASE=','MIDI MAP ','MIDI STORAGE','MIDI MAP STORAGE'))))
                    if self.workspace=='Diagnostics':self.refresh_log()
                elif typ=='library':
                    self.receive_library(*v)
                elif typ=='export':
                    path,blob=v
                    try:Path(path).write_bytes(blob);self.foot.configure(text=f'Exported {path}')
                    except OSError as e: self.foot.configure(text=str(e))
        except queue.Empty:pass
        if self.connected and time.monotonic()-self.laststate>2.5:self.status.configure(text='STALE SNAPSHOT',fg=GOLD)
        self.refresh_selector()
        self.root.after(70,self.drain)
    def show(self,w):
        if self.workspace!=w and self.slider_drag:self.cancel_mix()
        self.workspace=w;self.signature=None
        for x,b in self.ws_buttons.items():b.configure(bg=GOLD if x==w else PANEL2,fg=BG if x==w else TEXT)
        for c in self.body.winfo_children():c.destroy()
        if w=='Editor':self.build_editor()
        elif w=='Mixer':self.build_mixer()
        elif w=='Library':self.build_library()
        elif w=='MIDI':self.build_midi()
        else:self.build_diag()
        if self.state:self.update_state(self.state)
    def build_editor(self):
        self.page_buttons={};nav=self.frame(self.body,BG);nav.pack(fill='x')
        for j,i in enumerate(ORDER):
            b=self.button(nav,PAGES[i],lambda x=i:self.edit(0,x));b.grid(row=j//6,column=j%6,sticky='ew',padx=2,pady=2);nav.grid_columnconfigure(j%6,weight=1);self.page_buttons[i]=b
        bar=self.frame(self.body,BG);bar.pack(fill='x',pady=8);self.editor_title=self.label(bar,'SOUND EDITOR',16,GOLD,True);self.editor_title.pack(side='left');self.button(bar,'FX SHIFT',self.toggle_shift).pack(side='right');self.label(bar,'EDIT STEP',10,MUTED).pack(side='right',padx=6)
        self.step_buttons={}
        for n in (10,5,2,1):
            b=self.button(bar,str(n),lambda v=n:self.choose_step(v));b.pack(side='right',padx=2);self.step_buttons[n]=b
        self.choose_step(self.step.get())
        foot=self.frame(self.body,BG);foot.pack(side='bottom',fill='x',pady=(4,0))
        self.editor=self.frame(self.body,BG);self.editor.pack(fill='both',expand=True);self.label(self.editor,'Connect a protocol 3 device to edit its live parameters.',14,MUTED).pack(pady=25)
        for label,k,a,v in [('SEL −',2,0,-1),('SEL +',2,0,1),('ALGO −',2,1,-1),('ALGO +',2,1,1),('REC',1,13,0),('SELECT',1,3,0),('REST/OFF',1,10,0),('OCT −',1,0,0),('OCT +',1,1,0)]:self.button(foot,label,lambda k=k,a=a,v=v:self.edit(k,a,v)).pack(side='left',fill='x',expand=True,padx=2)
    def choose_step(self,v):
        self.step.set(v)
        for n,b in self.step_buttons.items():b.configure(bg=GOLD if n==v else PANEL2,fg=BG if n==v else TEXT)
    def toggle_shift(self):self.shift.set(not self.shift.get());self.signature=None;self.update_state(self.state) if self.state else None
    def card_edit(self,i,d):self.edit(9,(2+i)|(128 if self.shift.get() else 0),d*self.step.get())
    def render_editor(self,s):
        for i,b in self.page_buttons.items():b.configure(bg=GOLD if i==s.page else PANEL2,fg=BG if i==s.page else TEXT)
        self.editor_title.configure(text=PAGES[s.page]+('   /   FX SHIFT' if self.shift.get() else '   /   SOUND & ARRANGEMENT'))
        cards=s.cards[4:] if self.shift.get() else s.cards[:4];mode,count,cursor,playing,pattern,section,on,flags,bars=s.grid
        sig=(s.page,bool(self.shift.get()),tuple((en,l) for en,l,v in cards),mode,count,bars>0)
        if sig!=self.signature:
            self.signature=sig
            for c in self.editor.winfo_children():c.destroy()
            row=self.frame(self.editor,BG);row.pack(fill='x',pady=4);self.card_values=[]
            for i,(en,l,v) in enumerate(cards):
                card=self.frame(row);card.grid(row=0,column=i,sticky='nsew',padx=4);row.grid_columnconfigure(i,weight=1,uniform='cards');self.label(card,l or '—',12,MUTED,True,PANEL).pack(anchor='center',pady=(6,0));val=self.label(card,v or '—',25,TEXT,True,PANEL);val.pack(anchor='center',pady=4);self.card_values.append(val)
                b=self.frame(card,PANEL);b.pack(fill='x',padx=8,pady=(0,6));
                for d in (-1,1):
                    btn=self.button(b,'−' if d<0 else '+',lambda i=i,d=d:self.card_edit(i,d));btn.pack(side='left',fill='x',expand=True,padx=3);btn.configure(state='normal' if en else 'disabled')
            self.context=self.label(self.editor,'',11,MUTED);self.context.pack(fill='x',padx=6,pady=3);self.grid_buttons=[];self.action_buttons=[];self.section_buttons=[];self.key_buttons=[]
            if mode:
                grid=self.frame(self.editor,BG);grid.pack(fill='both',expand=True);cols=4 if mode==1 else 8
                for i in range(count):
                    b=self.button(grid,'',lambda i=i:self.seq(i));b.grid(row=i//cols,column=i%cols,sticky='nsew',padx=3,pady=3);grid.grid_columnconfigure(i%cols,weight=1);grid.grid_rowconfigure(i//cols,weight=1);self.grid_buttons.append(b)
                a=self.frame(self.editor,BG);a.pack(fill='x',pady=3)
                actions={1:[('1 BAR',40),('2 BARS',41)] if bars else [],2:[('SEQ '+c,16+i) for i,c in enumerate('ABCD')]+[('REST + NEXT',24)],3:[('PAT '+c,16+i) for i,c in enumerate('ABCD')]+[('REST + NEXT',24)],4:[(n,26+i) for i,n in enumerate(['END','SET A','SET B','SET C','SET D'])]+[('SONG ON/OFF',25)],5:[(n,20+i) for i,n in enumerate(['INTRO','MAIN','LIFT','OUTRO'])]+[(n,32+i) for i,n in enumerate(['STR','BASS','DRUM','AIR','BASS B','HOLD','TAMB'])]+[('ORDER',25)],6:[('AUDITION',42),('CLEAR EVENT',43)]}[mode]
                for n,i in actions:
                    b=self.button(a,n,lambda i=i:self.seq(i));j=len(self.action_buttons);cols=6 if len(actions)>7 else len(actions);b.grid(row=j//cols,column=j%cols,sticky='ew',padx=2,pady=1);a.grid_columnconfigure(j%cols,weight=1);self.action_buttons.append((i,b))
            elif s.page==11:
                a=self.frame(self.editor,BG);a.pack(fill='x',pady=8)
                for i,n in enumerate(['INTRO','MAIN','LIFT','OUTRO']):
                    b=self.button(a,n,lambda i=i:self.edit(6,i));b.pack(side='left',expand=True,fill='x',padx=4);self.section_buttons.append(b)
            # Original virtual keys are contextual, not a generic MIDI keyboard.
            kf=self.frame(self.editor,BG);kf.pack(fill='x',pady=4);self.label(kf,'CONTEXT KEYS',10,MUTED).pack(anchor='w');keys=self.frame(kf,BG);keys.pack(fill='x')
            for i in range(27):
                b=self.button(keys,str(i+1),lambda i=i:self.edit(3,i,100),PANEL2);b.grid(row=i//14,column=i%14,sticky='ew',padx=1,pady=1);keys.grid_columnconfigure(i%14,weight=1);self.key_buttons.append(b)
        for i,b in enumerate(self.key_buttons):
            n=29+i+12*s.oct; b.configure(text=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'][n%12]+str(n//12-1))
        for i,b in enumerate(self.section_buttons):b.configure(bg=GOLD if i==s.section else TEAL if i==s.next_section else PANEL2,fg=BG if i==s.section else TEXT)
        for i,(_,_,v) in enumerate(cards):self.card_values[i].configure(text=v or '—')
        self.context.configure(text='  •  '.join(s.context[:4])[:145])
        for i,b in enumerate(self.grid_buttons):b.configure(text=f'{i+1:02d}\n{s.labels[i]}',bg=GOLD if i==cursor else TEAL if i==playing and s.run else PANEL,fg=BG if i==cursor else TEXT)
        for i,b in self.action_buttons:
            active=(mode in (2,3) and i==16+pattern) or (mode==5 and (i==20+section or 32<=i<39 and flags&(1<<(i-32)) or i==25 and on)) or (mode==4 and i==25 and on) or (mode==1 and i==39+bars)
            b.configure(bg=GOLD if active else PANEL2,fg=BG if active else TEXT)
    def seq(self,i):
        if self.state:self.edit(13,i,self.state.page)
    def build_mixer(self):
        self.label(self.body,'PERFORMANCE MIXER',18,GOLD,True).pack(anchor='w',pady=8);row=self.frame(self.body,BG);row.pack(fill='both',expand=True);self.faders=[];self.fader_values=[0]*6;self.peak_values=[0]*6;self.meters=[];self.mixvals=[];self.mutes=[];self.solos=[]
        for i in range(6):
            card=self.frame(row,PANEL);card.grid(row=0,column=i,sticky='nsew',padx=5);row.grid_columnconfigure(i,weight=1,uniform='mix');row.grid_rowconfigure(0,weight=1)
            self.label(card,PARTS[i],13,GOLD if i==5 else TEXT,True,PANEL).pack(anchor='center',pady=10);v=self.label(card,'0',24,TEXT,True,PANEL);v.pack(anchor='center');self.mixvals.append(v)
            center=self.frame(card,PANEL);center.pack(fill='both',expand=True,padx=12,pady=8)
            scale=tk.Canvas(center,width=76,bg=PANEL,highlightthickness=0);scale.pack(side='left',expand=True,fill='both');self.faders.append(scale)
            scale.bind('<Configure>',lambda e,i=i:self.paint_fader(i));scale.bind('<ButtonPress-1>',lambda e,i=i:self.begin_fader(i,e));scale.bind('<B1-Motion>',lambda e,i=i:self.drag_fader(i,e));scale.bind('<ButtonRelease-1>',lambda e,i=i:self.release_fader(i,e))
            meter=tk.Canvas(center,width=24,bg=BG,highlightthickness=0);meter.pack(side='right',fill='y',padx=4);self.meters.append(meter);meter.bind('<Configure>',lambda e,i=i:self.paint_meter(i))
            if i<5:
                m=self.button(card,'MUTE',lambda i=i:self.mix_toggle(i,False));m.pack(fill='x',padx=8,pady=3);self.mutes.append(m);b=self.button(card,'SOLO',lambda i=i:self.mix_toggle(i,True));b.pack(fill='x',padx=8,pady=(0,8));self.solos.append(b)
            else:self.button(card,'ALL ON',lambda:self.edit(12,32)).pack(fill='x',padx=8,pady=10)
        self.label(self.body,'Master meter PRE • peak windows from the actual DSP mixer • live faders • latest value sent during drag',10,MUTED).pack(anchor='w',pady=8)
    def paint_fader(self,i):
        c=self.faders[i];c.delete('all');w=c.winfo_width();h=c.winfo_height();x=w/2;top=14;bottom=max(top+1,h-14);y=bottom-(bottom-top)*self.fader_values[i]/100
        c.create_rectangle(x-4,top,x+4,bottom,fill=BG,outline='');c.create_rectangle(x-4,y,x+4,bottom,fill=TEAL,outline='')
        for j in range(0,101,20):
            yy=bottom-(bottom-top)*j/100;c.create_line(x-22,yy,x-13,yy,fill=MUTED)
        c.create_rectangle(x-27,y-7,x+27,y+7,fill=GOLD if i==5 else TEXT,outline='');c.create_line(x-20,y,x+20,y,fill=PANEL,width=2)
    def begin_fader(self,i,e):
        if not self.mix_ready():return
        self.slider_drag.add(i);self.drag_context[i]=(self.state.epoch,self.state.setup)
        self.drag_fader(i,e,True)
    def drag_fader(self,i,e,force=False):
        if i not in self.slider_drag:return
        if not self.mix_ready() or self.drag_context.get(i)!=(self.state.epoch,self.state.setup):self.cancel_mix();return
        h=self.faders[i].winfo_height();v=max(0,min(100,round(100*(h-14-e.y)/max(1,h-28))))
        if force or v!=self.fader_values[i]:
            self.fader_values[i]=v;self.mixvals[i].configure(text=str(v));self.paint_fader(i)
            self.send_mix(i,v,self.drag_context[i])
    def release_fader(self,i,e):
        if i not in self.slider_drag:return
        self.drag_fader(i,e,True);self.slider_drag.discard(i);self.drag_context.pop(i,None)
    def mix_toggle(self,i,solo):
        if self.state:self.edit(12,(24 if solo else 16)+i,int(not ((self.state.solo if solo else self.state.mute)&(1<<i))))
    def paint_meter(self,i):
        c=self.meters[i];c.delete('all');h=c.winfo_height();peak=self.peak_values[i];segments=20
        for j in range(segments):
            y=h-(j+1)*h/segments;c.create_rectangle(2,y+2,22,max(y+2,y+h/segments-1),fill=('#dd7771' if j>=18 else GOLD if j>=14 else TEAL) if peak>j*5 else PANEL2,outline='')
    def update_mix(self,s):
        for i,v in enumerate((*s.levels,s.master)):
            if i not in self.slider_drag and i not in self.mix_wait:self.fader_values[i]=v;self.mixvals[i].configure(text=str(v));self.paint_fader(i)
            self.peak_values[i]=s.peaks[i];self.paint_meter(i)
            if i<5:self.mutes[i].configure(bg=RED if s.mute&(1<<i) else PANEL2);self.solos[i].configure(bg=GOLD if s.solo&(1<<i) else PANEL2)
    def build_library(self):
        self.label(self.body,'FACTORY / USER LIBRARY',18,GOLD,True).pack(anchor='w',pady=8);area=self.frame(self.body,BG);area.pack(fill='both',expand=True);self.tree=ttk.Treeview(area,columns=('slot','name'),show='headings',selectmode='browse');self.tree.heading('slot',text='SLOT');self.tree.heading('name',text='PROGRAM NAME');self.tree.column('slot',width=100,stretch=False);self.tree.pack(side='left',fill='both',expand=True);scroll=ttk.Scrollbar(area,command=self.tree.yview);scroll.pack(side='left',fill='y');self.tree.configure(yscrollcommand=scroll.set);self.tree.bind('<Double-1>',lambda e:self.load_selected());buttons=self.frame(area,BG);buttons.pack(side='right',fill='y',padx=10)
        for n,f in [('REFRESH SD',self.refresh_catalog),('LOAD',self.load_selected),('SAVE / OVERWRITE',self.save_selected),('SAVE AS',self.save_as),('COPY',self.copy_selected),('RENAME',self.rename_selected),('DELETE',self.delete_selected),('EXPORT CURRENT',lambda:self.export(False)),('EXPORT USER SLOT',lambda:self.export(True)),('IMPORT .JVL',self.import_file)]:self.button(buttons,n,f).pack(fill='x',pady=3)
        self.refresh_tree()
    def refresh_tree(self):
        sel=self.tree.selection();y=self.tree.yview();self.tree.delete(*self.tree.get_children())
        for i in range(160):self.tree.insert('','end',iid=str(i),values=(f'P{i:02d}' if i<32 else f'U{i-32:03d}',self.names.get(i,'…') or 'EMPTY'))
        if sel and self.tree.exists(sel[0]):self.tree.selection_set(sel[0])
        if y:self.tree.yview_moveto(y[0])
    def selected(self,user=False):
        s=self.tree.selection()
        if not s:return None
        i=int(s[0]);return None if user and i<32 else i
    def load_selected(self):
        i=self.selected()
        if i is not None:
            if self.program_ready() and (i<32 or (self.sd and self.names.get(i))):self.send('program',i)
            else:self.foot.configure(text='Program unavailable • refresh the library',fg=GOLD)
    def ask_name(self,title):
        n=simpledialog.askstring(title,'Name (max. 23 ASCII characters)',parent=self.root)
        if n is None:return None
        try:return valid_name(n)
        except ValueError as e:messagebox.showerror(title,str(e));return None
    def save_selected(self):
        i=self.selected(True)
        if i is not None and messagebox.askyesno('SAVE',f'Save current setup to U{i-32:03d} (overwrite)? Stop and release notes first.'):self.cmd(f'@SAVE {i-32}')
    def save_as(self):
        i=self.selected(True)
        if i is not None:
            n=self.ask_name('SAVE AS');
            if n:self.cmd(f'@SAVEAS {i-32} {n}')
    def copy_selected(self):
        i=self.selected(True)
        if i is not None:
            dest=simpledialog.askinteger('COPY','Empty destination slot 0–127',minvalue=0,maxvalue=127,parent=self.root)
            if dest is not None:self.cmd(f'@COPY {i-32} {dest}')
    def rename_selected(self):
        i=self.selected(True)
        if i is not None:
            n=self.ask_name('RENAME');
            if n:self.cmd(f'@RENAME {i-32} {n}')
    def delete_selected(self):
        i=self.selected(True)
        if i is not None and messagebox.askyesno('DELETE',f'Delete U{i-32:03d}?'):self.cmd(f'@DELETE {i-32}')
    def export(self,selected):
        i=self.selected(True) if selected else None
        if selected and i is None:return
        p=filedialog.asksaveasfilename(defaultextension='.jvl',filetypes=[('JOVILABIUM JVL1','*.jvl'),('All files','*.*')])
        if p:self.send('export',f'@PCEXPORT {i-32}' if selected else '@PCEXPORT',p)
    def import_file(self):
        i=self.selected(True)
        if i is None:return
        p=filedialog.askopenfilename(filetypes=[('JOVILABIUM setup','*.jvl *.A *.B'),('All files','*.*')])
        if not p:return
        try:_,n,payload=unpack_record(Path(p).read_bytes())
        except Exception as e:messagebox.showerror('IMPORT',str(e));return
        if messagebox.askyesno('IMPORT',f'Import {n} to empty U{i-32:03d}? Stop and release notes first.'):self.send('import',i-32,n,payload)
    def build_midi(self):
        self.label(self.body,'MIDI CONFIGURATION',18,GOLD,True).pack(anchor='w',pady=10);card=self.frame(self.body);card.pack(fill='x');self.label(card,'BASE CHANNEL',12,MUTED,True,PANEL).pack(anchor='w',padx=10,pady=8);r=self.frame(card);r.pack(fill='x',padx=10)
        for i in range(1,13):self.button(r,str(i),lambda i=i:self.cmd(f'@MIDI BASE {i}')).pack(side='left',expand=True,fill='x',padx=2)
        self.label(card,'CLOCK SOURCE',12,MUTED,True,PANEL).pack(anchor='w',padx=10,pady=8);r=self.frame(card);r.pack(fill='x',padx=10)
        for i,n in enumerate(['INT','EXT DIN','EXT USB']):self.button(r,n,lambda i=i:self.cmd(f'@MIDI CLOCK {i}')).pack(side='left',expand=True,fill='x',padx=3)
        self.label(card,'MIDI LEARN TARGET (select, then LEARN and move controller)',12,MUTED,True,PANEL).pack(anchor='w',padx=10,pady=8);r=self.frame(card);r.pack(fill='x',padx=10)
        for i,n in enumerate(PARTS[:5]):self.button(r,n,lambda i=i:self.cmd(f'@MIDI TARGET {i}')).pack(side='left',expand=True,fill='x',padx=3)
        r=self.frame(card);r.pack(fill='x',padx=10,pady=10)
        for n,c in [('LEARN','@MIDI LEARN'),('CLEAR','@MIDI CLEAR'),('PANIC','@MIDI PANIC'),('READ CONFIG','@MIDISTATS')]:self.button(r,n,lambda c=c:self.cmd(c)).pack(side='left',expand=True,fill='x',padx=3)
        self.midi_readback=self.label(self.body,'READ CONFIG displays the actual MIDI settings and learned mappings.',11,MUTED);self.midi_readback.configure(wraplength=1050,justify='left');self.midi_readback.pack(fill='x',pady=12)
        self.label(self.body,'NVS saves when the device is idle.',11,MUTED).pack(anchor='w')
    def build_diag(self):
        self.label(self.body,'SYSTEM DIAGNOSTICS',18,GOLD,True).pack(anchor='w',pady=8);r=self.frame(self.body,BG);r.pack(fill='x')
        for n in ['DIAG','UISTATS','MIDISTATS','SDSTATS','LIBSTATS','BOOTSTATS','SEQSTATS','MIXSTATS','PCSTATS','RESOURCE','BENCH']:self.button(r,n,lambda n=n:self.cmd('@'+n)).pack(side='left',expand=True,fill='x',padx=1)
        self.log=tk.Text(self.body,bg=PANEL,fg=TEXT,font=('Consolas',10),wrap='word',relief='flat');self.log.pack(fill='both',expand=True,pady=10);self.refresh_log()
    def refresh_log(self):self.log.configure(state='normal');self.log.delete('1.0','end');self.log.insert('end','\n'.join(self.log_lines));self.log.see('end');self.log.configure(state='disabled')
    def update_state(self,s):
        if self.state and ((self.state.epoch,self.state.setup)!=(s.epoch,s.setup) or s.bench):self.cancel_mix()
        self.state=s
        if self.active_setup!=s.setup:
            self.active_setup=s.setup;self.bank.set('FACTORY' if s.setup<32 else 'USER')
        if s.setup<32 or self.sd:self.names[s.setup]=s.name
        self.program.configure(text=self.program_label(s.setup,s.name));self.refresh_selector();self.status.configure(text=f'{s.bpm} BPM   /   '+('BENCH' if s.bench else 'RUNNING' if s.run else 'STOPPED'),fg=TEAL if s.run else MUTED)
        if self.workspace=='Editor':self.render_editor(s)
        elif self.workspace=='Mixer':self.update_mix(s)

if __name__=='__main__':
    root=tk.Tk();demo='--preview' in sys.argv;app=Studio(root,demo)
    if demo:
        f=Path(__file__).with_name('preview_state.txt');app.update_state(parse_state(f.read_text().strip()));app.foot.configure(text='OFFLINE PREVIEW • captured native engine state, no hardware connection')
    root.mainloop()
