# SPDX-License-Identifier: GPL-3.0-only
import threading, queue, time
from collections import deque
from protocol import parse_state, parse_list, parse_export, upload_commands, unpack_record

class Link(threading.Thread):
    def __init__(self, port, events, serial_factory=None):
        super().__init__(daemon=True); self.port=port; self.events=events; self.tasks=queue.Queue(12); self.done=threading.Event(); self.ser=None; self.buffer=bytearray(); self.factory=serial_factory; self.catalog_pending=deque(range(20)); self.mix_lock=threading.Lock(); self.mix_pending={}; self.mix_last=0.0; self.mix_serial=0
    def emit(self,*e): self.events.put(e)
    def submit(self,*task):
        try:
            self.tasks.put_nowait(task)
            if task[0] != 'mix_control':self.clear_mix()
            return True
        except queue.Full: self.emit('error','Command queue full');return False
    def submit_mix(self,epoch,setup,target,value):
        if self.done.is_set() or not epoch or not 0<=target<6 or not 0<=value<=100:return None
        with self.mix_lock:
            self.mix_serial+=1
            ticket=self.mix_serial
            self.mix_pending.pop(target,None)
            self.mix_pending[target]=(epoch,setup,target,value,ticket)
            return ticket
    def clear_mix(self):
        with self.mix_lock:self.mix_pending.clear()
    def pop_mix(self):
        with self.mix_lock:
            if not self.mix_pending:return None
            k=next(iter(self.mix_pending));return self.mix_pending.pop(k)
    def has_mix(self):
        with self.mix_lock:return bool(self.mix_pending)
    def close(self): self.done.set();self.clear_mix()
    def request(self,cmd,prefix,timeout=2):
        if self.done.is_set(): raise RuntimeError('Disconnected')
        if len(cmd.encode('ascii'))>95 or '\n' in cmd or '\r' in cmd: raise ValueError('invalid command')
        self.ser.write((cmd+'\n').encode('ascii')); end=time.monotonic()+timeout
        while time.monotonic()<end and not self.done.is_set():
            chunk=self.ser.read(min(4096,max(1,self.ser.in_waiting)))
            self.buffer.extend(chunk)
            if len(self.buffer)>32768: self.buffer.clear(); raise RuntimeError('serial framing overflow')
            while b'\n' in self.buffer:
                line,_,self.buffer=self.buffer.partition(b'\n'); s=line.rstrip(b'\r').decode('ascii','replace')
                if (prefix(s) if callable(prefix) else s.startswith(prefix)): return s
                self.emit('log',s)
        raise TimeoutError(f'No response: {cmd.split()[0]}')
    def poll(self):
        s=self.request('@PCSTATE','PCSTATE',1.5)
        if not s.startswith('PCSTATE 3|'):raise RuntimeError('Protocol 3 firmware required')
        state=parse_state(s);self.emit('state',state);return state
    def run(self):
        try:
            if self.factory: candidates=[self.port]; factory=self.factory
            else:
                import serial
                from serial.tools import list_ports
                factory=serial.Serial
                candidates=[self.port] if self.port!='AUTO' else [p.device for p in list_ports.comports() if p.vid==0x303a or 'espressif' in (p.description or '').lower()]
            for port in candidates:
                try:
                    self.ser=factory(port,115200,timeout=.08,write_timeout=.5); self.buffer.clear()
                    # No DTR/RTS reset pulse intentionally requested. Driver may still toggle on open.
                    for attempt in range(3):
                        try:
                            state=self.poll()
                            if not state.epoch:raise RuntimeError('Compatible firmware required (Studio protocol 3)')
                            break
                        except (TimeoutError,ValueError):
                            if attempt==2: raise
                            time.sleep(.4)
                    self.emit('connected',port);break
                except Exception as e:
                    if self.ser: self.ser.close();self.ser=None
                    self.emit('log',str(e))
            if not self.ser: raise RuntimeError('No protocol 3 device found; check firmware and COM port')
            last=0
            while not self.done.is_set():
                try: task=self.tasks.get(timeout=.02)
                except queue.Empty: task=None
                if task:
                    try: self.execute(task)
                    except Exception as e: self.emit('error',str(e))
                    self.emit('finished',task[0]);last=0
                if not task and time.monotonic()-self.mix_last>=.06:
                    mix=self.pop_mix()
                    if mix:
                        self.mix_last=time.monotonic()
                        self.execute_mix(mix)
                if time.monotonic()-last>.25:
                    state=self.poll();last=time.monotonic()
                    if self.catalog_pending and self.tasks.empty() and not state.bench and not self.has_mix():
                        p=self.catalog_pending.popleft()
                        try:self.read_library_page(p)
                        except Exception as e:self.emit('error',f'Library page {p}: {e}; use REFRESH')
        except Exception as e: self.emit('error',str(e))
        finally:
            if self.ser: self.ser.close()
            self.emit('disconnected',None)
    def execute_mix(self,mix):
        epoch,setup,target,value,ticket=mix
        try:
            r=self.request(f'@PCMIX {epoch} {setup} {target} {value}','PCMIX ')
        except Exception:
            self.clear_mix();self.emit('mix_result',(ticket,target,False))
            raise  # timeout: outcome unknown, no retry and no subsequent commands
        ok=r==f'PCMIX OK {target} {value}'
        if not ok:self.clear_mix()
        self.emit('mix_result',(ticket,target,ok))
        if not ok:
            if not r.startswith('PCMIX REFUSED '):raise RuntimeError('Unexpected mixer response: '+r)
            self.emit('error',r+' • start a new gesture after hardware readback')
    def execute(self,task):
        typ,*a=task
        if typ=='edit':
            r=self.request(a[0],'PCEDIT ');self.emit('log',r)
            if r!='PCEDIT OK': raise RuntimeError(r+' • refresh selection and retry')
            time.sleep(.16)
        elif typ=='mix_control':
            # Switches are ordered commands, not coalesced with absolute faders.
            epoch,setup,target,value=a
            try:r=self.request(f'@PCMIX {epoch} {setup} {target} {value}','PCMIX ')
            except Exception:self.close();raise
            self.emit('log',r)
            if r!=f'PCMIX OK {target} {value}':raise RuntimeError(r)
        elif typ=='program':
            self.load_program(a[0])
        elif typ=='list':
            for p in a[0]:
                self.read_library_page(p);self.poll()
        elif typ=='export':
            blob=parse_export(self.request(a[0],'PCEXPORT '));self.emit('export',(a[1],blob))
        elif typ=='library_write':
            r=self.request(a[0],'LIB ');self.emit('log',r)
            if not r.startswith('LIB WRITE PENDING '):raise RuntimeError(r)
            self.wait_storage()
            for p in range(4,20):self.read_library_page(p);self.poll()
        elif typ=='import':
            slot,name,payload=a
            try:
                for cmd,expected in upload_commands(slot,name,payload):
                    r=self.request(cmd,expected.split()[0]+' ')
                    if r!=expected: raise RuntimeError(r)
                self.wait_storage()
                self.emit('log',f'Imported U{slot:03d} (SD commit verified)')
                page=4+slot//8;self.read_library_page(page)
                return
            except Exception:
                try:self.request('@PCABORT','PCABORT ')
                except Exception:pass
                raise
        elif typ=='command':
            cmd=a[0]
            # Commands without acknowledgements use existing protocol and are read back on the next poll.
            if len(cmd.encode('ascii'))>95 or '\n' in cmd or '\r' in cmd: raise ValueError('invalid command')
            self.ser.write((cmd+'\n').encode('ascii'));time.sleep(.12)
        else: raise ValueError('unknown task')

    def read_library_page(self,p):
        page,online,names=parse_list(self.request(f'@PCLIST {p}','PCLIST '))
        if page!=p:raise RuntimeError('Unexpected library page')
        if p in self.catalog_pending:self.catalog_pending.remove(p)
        self.emit('library',(page,online,names))

    def load_program(self,i):
        if not isinstance(i,int) or not 0<=i<160:raise ValueError('invalid program')
        cmd=f'@LOAD {i}' if i<32 else f'@USER {i-32}'
        prefix=f'LIB LOAD P{i:02d} ' if i<32 else f'LIB LOAD U{i-32:03d} '
        # Match the requested slot, not an unrelated asynchronous LIB report.
        r=self.request(cmd,lambda line:line.startswith((prefix,'LIB BUSY/INVALID','LIB EMPTY ','LIB INVALID ')))
        if not r.startswith(prefix):raise RuntimeError(r)
        end=time.monotonic()+2
        while time.monotonic()<end:
            if self.poll().setup==i:
                self.emit('log',r);return
            time.sleep(.10)
        raise RuntimeError('Recall acknowledged but current hardware program differs; check active program')

    def wait_storage(self):
        # Do not interpret queue acceptance as success. Existing SD service
        # verifies the new generation before publishing STATUS=2.
        end=time.monotonic()+8
        while time.monotonic()<end:
            r=self.request('@LIBSTATS','LIB ACTIVE=')
            if 'BUSY=0 ' in r:
                if 'STATUS=2 ' not in r:raise RuntimeError('SD save failed or outcome changed: '+r)
                return
            time.sleep(.2)
        raise TimeoutError('SD commit outcome unknown; refresh library before retry')
