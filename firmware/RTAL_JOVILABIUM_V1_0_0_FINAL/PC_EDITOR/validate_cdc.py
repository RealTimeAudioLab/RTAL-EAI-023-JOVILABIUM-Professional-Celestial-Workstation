# SPDX-License-Identifier: GPL-3.0-only
"""V0.9A optional real USB CDC probe; no SD or NVS writes are requested.
Default read-only. --mixer changes and restores six mixer values when stopped.
Run without Studio/Serial Monitor or other MIDI/TFT interactions.
"""
import argparse
import queue
import time
from transport import Link
from protocol import parse_state, parse_list, parse_export, unpack_record


def state(link):
    raw = link.request('@PCSTATE', 'PCSTATE', 2)
    if not raw.startswith('PCSTATE 3|'):raise RuntimeError('Protocol 3 firmware required')
    s = parse_state(raw)
    if not s.epoch:
        raise RuntimeError('Studio protocol 3 required')
    return s


def levels(s):
    return (*s.levels, s.master)


def idle(s):
    return not (s.run or s.bench or s.pending)


def check(link, mixer=False):
    first = state(link)
    if not idle(first):
        raise RuntimeError('Stop, release all notes, wait for idle before validation')
    ctx = (first.epoch, first.setup)
    before = levels(first)
    print(f'CDC STATE PASS setup={first.setup} epoch={first.epoch} levels={before}')
    names = []
    online = None
    for p in range(20):
        page, sd, row = parse_list(link.request(f'@PCLIST {p}', 'PCLIST '))
        if page != p or (online is not None and sd != online):
            raise RuntimeError('Catalog changed during probe')
        online = sd
        names.extend(row)
    if len(names) != 160 or not all(names[:32]):
        raise RuntimeError('Incomplete factory catalog')
    print(f'CDC CATALOG PASS factory=32 user={sum(bool(x) for x in names[32:])} sd={int(online)}')
    def exported():
        return unpack_record(parse_export(link.request('@PCEXPORT', 'PCEXPORT ')))[2]
    payload = exported()
    print('CDC EXPORT PASS RR02=240 JVL1=284 locally generated CRC32 verified (not wire CRC)')
    print(link.request('@PCSTATS', 'PC STATS '))
    if not mixer:
        print('CDC SUMMARY READ_ONLY PASS; mixer mutation, physical MIDI and listening not tested')
        return
    def readback(expected):
        until = time.monotonic() + 3
        while time.monotonic() < until:
            s = state(link)
            if (s.epoch, s.setup) != ctx or not idle(s):
                raise RuntimeError('Program/transport changed; no further edits sent')
            if levels(s) == tuple(expected):
                return s
            time.sleep(.10)
        raise RuntimeError(f'Readback mismatch, expected={expected}')
    def set_value(target, value):
        r = link.request(f'@PCMIX {ctx[0]} {ctx[1]} {target} {value}', 'PCMIX ')
        if r != f'PCMIX OK {target} {value}':
            raise RuntimeError(r)
    readback(before)
    for i, original in enumerate(before):
        expected = list(before)
        expected[i] = original + 1 if original < 100 else original - 1
        set_value(i, expected[i]); readback(expected)
        set_value(i, original); readback(before)
        print(f'CDC MIX PASS target={i} changed={expected[i]} restored={original}')
    wrong_epoch = 2 if ctx[0] == 1 else 1
    r = link.request(f'@PCMIX {wrong_epoch} {ctx[1]} 0 {before[0]}', 'PCMIX ')
    if r != 'PCMIX REFUSED RECALL':
        raise RuntimeError('Stale generation guard: '+r)
    readback(before)
    if exported() != payload:
        raise RuntimeError('Record differs after mixer restoration')
    print('CDC STALE RECALL PASS (one expected refusal)')
    print(link.request('@PCSTATS', 'PC STATS '))
    print('CDC SUMMARY MIXER PASS 12 accepted values, 6 changed/restored channels, 1 intentional rejection')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--port', required=True, help='Explicit device, e.g. COM9')
    ap.add_argument('--mixer', action='store_true', help='Explicitly allow temporary mixer value changes')
    args = ap.parse_args()
    import serial
    link = Link(args.port, queue.Queue())
    try:
        link.ser = serial.Serial(args.port, 115200, timeout=.08, write_timeout=.5)
        time.sleep(3)  # COM open may reset some boards
        check(link, args.mixer)
        return 0
    except Exception as e:
        print('CDC SUMMARY FAIL:', e)
        if args.mixer:
            print('Do not save an uncertain edit. Check current values; an interrupted test may leave a temporary level changed. No blind resend.')
        return 1
    finally:
        if link.ser:
            link.ser.close()


if __name__ == '__main__':
    raise SystemExit(main())
