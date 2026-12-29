# SPDX-License-Identifier: GPL-3.0-only
"""Studio protocol v3 (v1 offline snapshots supported) and JVL1 storage."""
import struct, zlib
from dataclasses import dataclass

def unhex(s): return bytes.fromhex(s).decode('ascii', errors='replace')
@dataclass(frozen=True)
class State:
    seq:int; tag:int; setup:int; page:int; bpm:int; run:int; bench:int; pending:int
    oct:int; section:int; next_section:int; name:str; master:int; mute:int; solo:int; levels:tuple; peaks:tuple; cards:tuple; grid:tuple; labels:tuple; context:tuple; epoch:int=0

def parse_state(line):
    p=line.split('|')
    if p[0] not in ('PCSTATE 1','PCSTATE 2','PCSTATE 3') or len(p)<52: raise ValueError('Studio snapshot expected')
    epoch=0
    if p[0] in ('PCSTATE 2','PCSTATE 3'):
        if len(p)<53: raise ValueError('Missing recall generation')
        epoch=int(p.pop());
        if not 0<epoch<=0xffffffff: raise ValueError('Invalid recall generation')
    nums=tuple(map(int,p[1:12])); a=tuple(map(int,p[13:27])); cards=[]
    for c in p[27:35]:
        en,l,v=c.split(','); cards.append((bool(int(en)),unhex(l),unhex(v)))
    grid=tuple(map(int,p[35].split(',')))
    if len(grid)!=9 or not 0<=grid[0]<=6 or not 0<=grid[1]<=16 or not 0<=nums[2]<160 or not 0<=nums[3]<12: raise ValueError('invalid snapshot')
    return State(*nums,unhex(p[12]),*a[:3],a[3:8],a[8:14],tuple(cards),grid,tuple(map(unhex,p[36:52])),tuple(map(unhex,p[52:])),epoch)

def valid_name(name):
    if not name or len(name)>23 or any(not 32<=ord(c)<=126 for c in name): raise ValueError('Name: 1–23 printable ASCII characters')
    return name

def pack_record(slot,name,payload):
    valid_name(name)
    if not 0<=slot<128 or len(payload)!=240 or payload[:4]!=b'RR02': raise ValueError('invalid RR02')
    body=struct.pack('<4I24s240s',0x314c564a,1,slot,1,name.encode('ascii'),payload)
    return body+struct.pack('<I',zlib.crc32(body))

def unpack_record(blob):
    if len(blob)!=284 or zlib.crc32(blob[:-4])!=struct.unpack_from('<I',blob,280)[0]: raise ValueError('JVL1 size/CRC error')
    magic,gen,slot,present,name,payload=struct.unpack('<4I24s240s',blob[:-4])
    if magic!=0x314c564a or not gen or not 0<=slot<128 or present!=1 or name[-1]!=0 or payload[:4]!=b'RR02': raise ValueError('invalid/empty JVL1')
    return slot,valid_name(name.split(b'\0',1)[0].decode('ascii')),payload

def parse_export(line):
    a=line.split(' ')
    if len(a)!=5 or a[:2]!=['PCEXPORT','OK']: raise ValueError(line)
    return pack_record(int(a[2]),unhex(a[3]),bytes.fromhex(a[4]))

def upload_commands(slot,name,payload):
    valid_name(name)
    if not 0<=slot<128 or len(payload)!=240 or payload[:4]!=b'RR02': raise ValueError('invalid data')
    yield f'@PCPUT {slot} {zlib.crc32(payload)} {name}', 'PCPUT OK'
    for n in range(0,240,30): yield f'@PCCHUNK {n} {payload[n:n+30].hex()}',f'PCCHUNK OK {n+30}'
    yield '@PCCOMMIT',f'PCCOMMIT PENDING U{slot:03d}'

def parse_list(line):
    p=line.split('|'); page=int(p[0].split()[1]); assert len(p)==10 and 0<=page<20
    return page,bool(int(p[1])),[unhex(s) for s in p[2:]]
