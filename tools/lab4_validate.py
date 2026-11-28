#!/usr/bin/env python3
"""Independent raw-UART validator. Clock samples, never wall time, define duration."""
import argparse,hashlib,json,re
from pathlib import Path

def validate(raw,build,minimum=3600000):
    samples=[];ids=set();boots=[];errors=[]
    for n,line in enumerate(raw.decode('ascii','replace').splitlines()):
        if line.startswith('BOOT '):boots.append(n)
        if line.startswith(('FATAL ','CLOCK_FAULT ')):errors.append(line)
        m=re.search(r'^METRICS .*build=(\S+)',line)
        if m:ids.add(m[1])
        m=re.search(r'^STATUS .*uptime_ms=(\d+)',line)
        if m:samples.append((n,int(m[1])))
    if ids!={build}:errors.append('missing/mismatched firmware build')
    if len(samples)<2:errors.append('too few STATUS samples')
    elapsed=None
    if len(samples)>=2:
        if any(samples[0][0]<b<=samples[-1][0] for b in boots):errors.append('reset inside interval')
        ds=[(b[1]-a[1])&0xffffffff for a,b in zip(samples,samples[1:])]
        if any(d>15000 for d in ds):errors.append('gap/regression >15000MCUms')
        elapsed=(samples[-1][1]-samples[0][1])&0xffffffff
        if elapsed<minimum:errors.append('continuous MCU interval below required duration')
    return {'valid':not errors,'errors':errors,'continuous_mcu_ms':elapsed,'samples':len(samples),'build_ids':sorted(ids),'raw_sha256':hashlib.sha256(raw).hexdigest()}
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('raw',type=Path);p.add_argument('--build',required=True);p.add_argument('--minimum',type=int,default=3600000);a=p.parse_args();r=validate(a.raw.read_bytes(),a.build,a.minimum);print(json.dumps(r,indent=2));raise SystemExit(0 if r['valid'] else 1)
