#!/usr/bin/env python3
"""Capture the owned stand; validate MCU continuity and exact executable identity."""
from pathlib import Path
from datetime import datetime,timezone
import argparse,hashlib,json,re,time,sys
import serial
p=argparse.ArgumentParser();p.add_argument('stand',type=Path);p.add_argument('--scenario',choices=['S1','S2','S3','rehearsal','bench','stack-on','stack-off','stack-adequate','heap','rate','flood','fault','startup','timeout'],required=True);p.add_argument('--milliseconds',type=int);p.add_argument('--rate',type=float,default=20);p.add_argument('--connect-seconds',type=int,default=60);p.add_argument('--passive',action='store_true');a=p.parse_args()
stand=a.stand.resolve();ident=json.loads((stand/'stand-identity.json').read_text());out=stand/'capture';out.mkdir(exist_ok=False)
collector_source=Path(__file__).read_bytes();(out/'collector.py').write_bytes(collector_source)
started_utc=datetime.now(timezone.utc).isoformat()
started=time.monotonic();last_progress=started;buffer=b'';first=latest=None;status_count=boots=fatals=0;stamps=[];lines=[];commands=[];verified=False;complete=False;error=None
requested=a.milliseconds or {'S1':150000,'S2':3601000,'S3':150000,'rehearsal':240000,'bench':30000,'stack-on':15000,'stack-off':15000,'stack-adequate':15000,'heap':15000,'rate':30000,'flood':30000,'fault':150000,'startup':150000,'timeout':150000}[a.scenario]
expected_elf=ident.get('elf_sha256',ident.get('files',{}).get('firmware.elf'))
actual=hashlib.sha256((stand/'firmware.elf').read_bytes()).hexdigest()
if actual!=expected_elf:raise SystemExit('Stand ELF changed since declaration')
diagnostic=a.scenario in ['bench','stack-on','stack-off','stack-adequate','heap']
port=None
try:
 while port is None:
  try:port=serial.serial_for_url('rfc2217://127.0.0.1:48507',baudrate=115200,timeout=(.001 if a.scenario in ['rate','flood'] else .05))
  except Exception:
   if time.monotonic()-started>a.connect_seconds:raise RuntimeError('Owned stand port unavailable within bound')
   time.sleep(.2)
 connected=time.monotonic();last_progress=connected
 with (out/'uart.raw').open('wb') as raw,(out/'commands.jsonl').open('w') as command_log:
  def send(command):
   if a.passive:return
   port.write((command+'\n').encode());row={'utc':datetime.now(timezone.utc).isoformat(),'host_monotonic':time.monotonic(),'command':command};commands.append(row);command_log.write(json.dumps(row)+'\n');command_log.flush()
  diagnostic=a.scenario in ['bench','stack-on','stack-off','stack-adequate','heap']
  if not diagnostic:send('STATS');send('LOG STATUS');send('STATUS')
  next_status=time.monotonic()+1;next_stream=next_status;next_stats=600000;fault_stage=0;flood_stage=0;longops_sent=False;first3_written=False
  while True:
   chunk=port.read(4096)
   if chunk:
    raw.write(chunk);raw.flush();buffer+=chunk
    while b'\n' in buffer:
     line,buffer=buffer.split(b'\n',1);s=line.decode('ascii','replace').rstrip('\r');lines.append(s)
     if s.startswith('BOOT '):
      boots+=1
      if boots>1 or first is not None:raise RuntimeError('Reset inside continuous interval')
     if not diagnostic and s.startswith('BOOT CargoSeal '):
      m=re.search(r'build=(\S+)',s)
      if not m or m[1]!=ident['build_id']:raise RuntimeError('Baseline BOOT build mismatch')
      verified=True;send('STATS');send('LOG STATUS')
     if s.startswith('FATAL '):
      fatals+=1
      if a.scenario=='heap' and s=='FATAL malloc_failed':complete=True
      elif a.scenario=='stack-on' and s=='FATAL stack_overflow':complete=True
      else:raise RuntimeError('Unexpected '+s)
     if s.startswith('CLOCK_FAULT'):raise RuntimeError('Firmware reported time fault')
     if diagnostic:
      if s.startswith('BOOT CargoSeal_OS '):
       m=re.search(r'build=(\S+)',s)
       if not m or m[1]!=ident['build_id']:raise RuntimeError('Diagnostic UART build mismatch')
       verified=True
      if s.startswith('BENCH START '):
       m=re.search(r'tick_hz=(\d+) mode=(\d+)',s)
       if not m or int(m[1])!=ident['expected_tick_hz'] or int(m[2])!=ident['expected_bench_mode']:raise RuntimeError('Diagnostic variant mismatch')
      if s.startswith('BENCH COMPLETE') and a.scenario=='bench':complete=True
      if s.startswith('STACK_OFF ') and a.scenario=='stack-off':complete=True
      if s.startswith('STACK_ADEQUATE ') and a.scenario=='stack-adequate':complete=True
     else:
      if s.startswith('METRICS '):
       m=re.search(r'build=(\S+)',s)
       if m and m[1]!=ident['build_id']:raise RuntimeError('UART build differs from frozen stand')
       verified=bool(m)
      m=re.search(r'^STATUS .*uptime_ms=(\d+)',s)
      if m:
       value=int(m[1]);now=time.monotonic()
       if latest is not None:
        delta=(value-latest)&0xffffffff
        if delta>15000:raise RuntimeError('MCU continuity gap/regression exceeds15s')
        if delta:last_progress=now
       latest=value;stamps.append(value);status_count+=1
       if first is None and verified:first=value;last_progress=now
   now=time.monotonic()
   if complete:break
   elapsed=None if first is None else (latest-first)&0xffffffff
   if a.scenario=='S2' and elapsed is not None and elapsed>=180000 and not first3_written:
    first3_written=True;(out/'S2.first3min.json').write_text(json.dumps({'utc':datetime.now(timezone.utc).isoformat(),'firmware_elf_sha256':actual,'build_id':ident['build_id'],'verified_identity':verified,'continuous_mcu_ms':elapsed,'first_mcu_ms':first,'last_mcu_ms':latest,'status_count':status_count,'boots':boots,'fatals':fatals,'max_status_gap_ms':max(((b-a)&0xffffffff for a,b in zip(stamps,stamps[1:])),default=0)},indent=2)+'\n')
   if elapsed is not None and elapsed>=requested:complete=True;break
   if not verified and now-connected>60:raise RuntimeError('No exact firmware identity within60hostseconds after connection')
   if now-last_progress>90:raise RuntimeError('No advancing MCU evidence for90hostseconds')
   if not diagnostic:
    if now>=next_status and a.scenario not in ['S3','rate']:
     send('STATUS');next_status=now+(5 if first is not None else 1)
    if a.scenario in ['S3','rate'] and now>=next_stream:
     send('STATUS');next_stream=now+1/a.rate
    if a.scenario=='S3' and elapsed is not None and elapsed>=1000 and not longops_sent:
     send('LOG DUMP');send('LOG ERASE');longops_sent=True
    if a.scenario=='flood' and elapsed is not None:
     if elapsed>=2000 and flood_stage==0:
      payload=b'X'*4096+b'\n';port.write(payload);row={'utc':datetime.now(timezone.utc).isoformat(),'command':'FLOOD X4096 LF','bytes':len(payload),'sha256':hashlib.sha256(payload).hexdigest()};commands.append(row);command_log.write(json.dumps(row)+'\n');command_log.flush();flood_stage=1
     if elapsed>=7000 and flood_stage==1:send('STATS');send('STATUS');flood_stage=2
    if a.scenario=='timeout' and elapsed is not None and elapsed>=2000 and fault_stage==0:send('ACK');fault_stage=1
    if a.scenario=='startup' and elapsed is not None and elapsed>=2000 and fault_stage==0:send('IMU ADDRESS 0x69');fault_stage=1
    if a.scenario=='fault' and elapsed is not None:
     if fault_stage<60 and elapsed>=2000+2000*fault_stage:
      send('IMU ADDRESS 0x69' if fault_stage%2==0 else 'IMU ADDRESS 0x68');fault_stage+=1
    if a.scenario=='S2' and elapsed is not None and elapsed>=next_stats:
     send('STATS');send('LOG STATUS');next_stats+=600000
  if not diagnostic:
   send('STATS');send('LOG STATUS');send('LOG DUMP');deadline=time.monotonic()+7
   while time.monotonic()<deadline:
    chunk=port.read(4096)
    if chunk:raw.write(chunk)
except Exception as exc:error=str(exc)
finally:
 if port:port.close()
 elapsed=None if first is None or latest is None else (latest-first)&0xffffffff
 valid=complete and error is None and ((diagnostic and verified) or (not diagnostic and verified and elapsed>=requested))
 result={'started_utc':started_utc,'finished_utc':datetime.now(timezone.utc).isoformat(),'collector_sha256':hashlib.sha256(collector_source).hexdigest(),'passive_fixture_input':a.passive,'scenario':a.scenario,'valid':valid,'error':error,'firmware_elf_sha256':actual,'stand_identity':ident,'requested_mcu_ms':requested,'first_mcu_ms':first,'last_mcu_ms':latest,'continuous_mcu_ms':elapsed,'status_count':status_count,'boot_rows_seen':boots,'fatal_rows_seen':fatals,'host_seconds':time.monotonic()-started,'raw_sha256':hashlib.sha256((out/'uart.raw').read_bytes()).hexdigest() if (out/'uart.raw').exists() else None,'rule':'Host elapsed never establishes MCU duration; diagnostic executables never establish CargoSeal product FRs.'}
 (out/('S2.result.json' if a.scenario=='S2' else 'result.json')).write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
 print(json.dumps(result,ensure_ascii=False),flush=True)
if not valid:sys.exit(1)
