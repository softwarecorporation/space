#!/usr/bin/env python3
"""Execute bounded SCI validation against malformed bytes and actual compiler artifacts."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--in',dest='compiler',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--artifacts',type=Path,nargs='*',default=[])
p.add_argument('--bootstrap',type=Path,help='also run the native .in compiler output on AArch64 QEMU')
a=p.parse_args();a.out=a.out.resolve();a.compiler=a.compiler.resolve()
if a.out.exists() and any(a.out.iterdir()):p.error('--out must be new or empty')
a.out.mkdir(parents=True,exist_ok=True)
validator=(ROOT/'components/sci-validate.in').read_bytes()
source=validator.decode().replace('package space.kernel','')
def put(data,offset,value):struct.pack_into('<Q',data,offset,value&0xffffffffffffffff)
def image():
 b=bytearray(144)
 for offset,value in enumerate([0x5343490000000002,20,0x48000040,len(b),1,80,1,96]):put(b,offset*8,value)
 b[64]=0xc3;b[72]=0xe8
 put(b,80,112);put(b,88,0);put(b,96,118);put(b,104,8)
 b[112:118]=b'entry\0';b[118:129]=b'serial-put\0'
 return b
cases=[]
def add(name,data,expected=0,available=None):cases.append((name,bytes(data),expected,len(data) if available is None else available))
add('valid-v2',image(),1)
b=image();b[80:112]=b[96:112]+b[80:96];put(b,40,96);put(b,56,80)
add('imports-before-exports',b)
# Non-adjacent nonempty tables (8-byte gap at 96..104): ordered passes, reversed fails.
b=image();b[96:144]=bytes(48);put(b,40,80);put(b,56,104)
put(b,80,120);put(b,88,0);put(b,104,126);put(b,112,8)
b[120:126]=b'entry\0';b[126:137]=b'serial-put\0'
add('exports-before-imports-gap',b,1)
r=bytearray(b);r[80:96]=b[104:120];r[104:120]=b[80:96];put(r,40,104);put(r,56,80)
add('imports-before-exports-gap',r)
v1=bytearray(40)
for offset,value in enumerate([0x5343490000000001,0,0x48000020,40]):put(v1,offset*8,value)
v1[32]=0xc3;add('valid-v1',v1,1)
for available in [0,7,31,32,63]:add('truncated-extent-'+str(available),image(),available=available)
for name,offset,value in [('magic',0,7),('size-negative',24,-1),('size-zero',24,0),('header-only',24,64),('size-past-extent',24,145),
 ('entry-negative',16,-1),('entry-unaligned',16,0x48000041),('export-count-negative',32,-1),('export-count-limit',32,4097),
 ('import-count-negative',48,-1),('import-count-limit',48,513),('export-table-negative',40,-1),('table-in-header',40,48),
 ('table-unaligned',40,81),('table-past-end',40,136),('overlapping-tables',56,80),('import-table-past-end',56,144),
 ('export-name-in-code',80,64),('export-name-past-end',80,144),('export-target-negative',88,-1),('export-target-in-metadata',88,16),
 ('import-name-in-table',96,96),('import-name-past-end',96,144),('import-site-negative',104,-1),('import-site-past-payload',104,12)]:
 b=image();put(b,offset,value);add(name,b)
b=image();b[112]=0;add('empty-export-name',b)
b=image();b[118:]=b'x'*(len(b)-118);add('unterminated-name',b)
b=image();b[72]=0xe9;add('not-call-rel32',b)
b=image()+bytes(5000-len(image()));put(b,24,len(b));put(b,16,0xfffff040);add('virtual-span-wrap',b)
for site in [8,9]:
 b=bytearray(160);b[:112]=image()[:112];put(b,24,len(b));put(b,48,2);put(b,80,128);put(b,96,134)
 put(b,112,134);put(b,120,site);b[64+site]=0xe8;b[128:134]=b'entry\0';b[134:145]=b'serial-put\0'
 add('duplicate-or-overlap-site-'+str(site),b)
for count,expected in [(255,1),(256,0)]:
 b=image()[:112]+b'x'*count+b'\0';put(b,24,len(b));put(b,48,0);put(b,56,96)
 add('name-length-'+str(count),b,expected)
# Empty tables can use zero offsets without causing a header-relative table read.
b=bytearray(72)
for offset,value in enumerate([0x5343490000000002,0,0x48000040,72,0,0,0,0]):put(b,offset*8,value)
b[64]=0xc3;add('valid-zero-tables',b,1)
# Single-empty-table header offset and payload-end boundary controls.
for label,offset,expected in [
 ('negative',-1,0),('zero',0,1),('in-header-1',1,0),('in-header-63',63,0),
 ('at-header-end',64,0),('before-exports',72,1),('at-export-end',96,1),
 ('at-size',144,1),('past-size',145,0)]:
 b=image();put(b,48,0);put(b,56,offset);add('exports-only-import-'+label,b,expected)
for label,offset,expected in [('zero-keeps-target',0,1),('before-exports-cuts-target',72,0)]:
 b=image();put(b,48,0);put(b,56,offset);put(b,88,8);add('exports-only-import-'+label,b,expected)
for label,offset,expected in [
 ('negative',-1,0),('zero',0,1),('in-header-1',1,0),('in-header-63',63,0),
 ('at-header-end',64,0),('cuts-import-site',72,0),('before-imports',80,1),
 ('at-import-table',96,1),('after-imports-at-size',144,1),('past-size',145,0)]:
 b=image();put(b,32,0);put(b,40,offset);add('imports-only-export-'+label,b,expected)
artifacts=[]
for path in a.artifacts:
 data=path.read_bytes();add('compiler-'+path.name,data,1)
 artifacts.append({'path':str(path.resolve()),'sha256':hashlib.sha256(data).hexdigest(),'size':len(data)})
source+='\nvar model-case:Int=0;var model-extent:Int=0;var model-bad-read:Int=0;var model-reads:Int=0;\n'
for i,(_,data,_,_) in enumerate(cases):source+='var model-image-'+str(i)+':[Int]=['+','.join(map(str,data))+'];\n'
source+='''fn load8(address:Int)->Int {
 model-reads+=1;
 if address<16 || address-16>=model-extent {model-bad-read+=1;return 0;}
'''.replace('address-16','address - 16')
for i in range(len(cases)):source+=f'if model-case=={i} {{return model-image-{i}[address - 16];}}\n'
source+='return 0;}\nfn load64(address:Int)->Int {let n=0;let i=0;while i<8{n=n|(load8(address+i)<<(i*8));i=i+1;}return n;}\n'
source+='fn main()->Int {\n'
for i,(name,data,expected,available) in enumerate(cases):
 source+=f'model-case={i};model-extent={available};model-bad-read=0;model-reads=0;\n'
 source+=f'if runtime-instance-image-valid(16,{available})!={expected} {{return {1000+i};}}\n'
 source+=f'if model-bad-read!=0 {{return {2000+i};}}\n'
source+='''model-bad-read=0;model-reads=0;
 if runtime-instance-image-valid(0,144)!=0 || runtime-instance-image-valid(0x100000000,144)!=0 || runtime-instance-image-valid(16,-1)!=0 || runtime-instance-image-valid(16,0x200001)!=0 || model-reads!=0{return 3000;}
 return 42;}
'''
fixture=a.out/'validation.in';fixture.write_text(source)
report={'source_sha256':hashlib.sha256(validator).hexdigest(),'compiler_sha256':hashlib.sha256(a.compiler.read_bytes()).hexdigest(),'cases':[{'name':n,'expected':e,'available':v,'actual_bytes':len(d)} for n,d,e,v in cases],'artifacts':artifacts,'profiles':[]}
for profile in ['default','lean','harden']:
 command=[str(a.compiler),'compile','--path',str(fixture),'--target','jit','--profile',profile,'--out',str(a.out/profile),'--json']
 result=subprocess.run(command,capture_output=True,text=True,timeout=120)
 (a.out/(profile+'.json')).write_text(result.stdout)
 data=json.loads(result.stdout);passed=result.returncode==0 and data.get('eval_result')=={'Int':42}
 report['profiles'].append({'profile':profile,'passed':passed,'result':data.get('eval_result'),'command':command})
 (a.out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
 if not passed:raise SystemExit('FAIL '+profile+': '+str(data.get('eval_result') or data.get('error')))
 print(f'PASS {profile}: {len(cases)} SCI cases; no reads outside trusted extent')

if a.bootstrap:
    # Keep the oracle on the host. The guest gets only the stride, extent and bytes.
    with (a.out/'images.bin').open('wb') as images:
        images.write(struct.pack('<Q',len(cases)))
        for _,data,_,extent in cases:
            padding = -len(data) % 8
            images.write(struct.pack('<QQ',16+len(data)+padding,extent))
            images.write(data)
            images.write(b'\xa5'*padding)
    program = validator + b'''
extern c fn fixtures() -> Int;
extern c fn uart(value: Int) -> Int;
fn main() -> Int {
  let p = fixtures()
  let count = load64(p)
  p = p + 8
  while count > 0 {
    let stride = load64(p)
    let extent = load64(p + 8)
    let valid = runtime-instance-image-valid(p + 16, extent)
    if valid != 0 && valid != 1 { return 1 }
    uart(48 + valid)
    p = p + stride
    count = count - 1
  }
  uart(10)
  return 0
}
'''
    bootstrap = a.bootstrap.resolve(strict=True)
    (a.out/'guest.in').write_bytes(program)
    with (a.out/'guest.s').open('wb') as assembly:
        subprocess.run([bootstrap],env={'PATH':'/no-toolchain'},input=program,
                       stdout=assembly,check=True,timeout=30)
    # QEMU virt: set the stack in RAM, write PL011, then issue PSCI SYSTEM_OFF.
    (a.out/'start.s').write_text('''
.text
.globl _start, _fixtures, _uart
_start:
  ldr x0, =0x47000000
  mov sp, x0
  bl _main
  ldr x0, =0x84000008
  hvc #0
1: b 1b
_uart:
  mov x1, #0x09000000
2: ldr w2, [x1, #24]
  tbnz w2, #5, 2b
  str w0, [x1]
  ret
_fixtures:
  ldr x0, =images
  ret
.section .rodata
.balign 8
images:
  .incbin "images.bin"
''')
    for name in ('start','guest'):
        subprocess.run(['clang','--target=aarch64-none-elf','-c',name+'.s','-o',name+'.o'],
                       cwd=a.out,check=True,timeout=30)
    subprocess.run(['ld.lld','-m','aarch64elf','-Ttext=0x40080000','-e','_start',
                    '--oformat=binary','start.o','guest.o','-o','kernel.bin'],
                   cwd=a.out,check=True,timeout=30)
    kernel = a.out/'kernel.bin'
    if kernel.stat().st_size >= 0x47000000 - 0x40080000 - 0x100000:
        raise SystemExit('FAIL bootstrap: images overlap the guest stack')
    command = ['qemu-system-aarch64','-machine','virt','-cpu','cortex-a57','-m','128M',
               '-nodefaults','-display','none','-monitor','none','-serial','stdio',
               '-no-reboot','-kernel','kernel.bin']
    with (a.out/'serial.log').open('w+b') as log:
        subprocess.run(command,cwd=a.out,stdout=log,timeout=30,check=True)
        log.seek(0)
        serial = log.read()
    expected = bytes(48+answer for _,_,answer,_ in cases) + b'\n'
    report['bootstrap'] = {'compiler_sha256':hashlib.sha256(bootstrap.read_bytes()).hexdigest(),
                           'kernel_sha256':hashlib.sha256(kernel.read_bytes()).hexdigest(),
                           'command':command,'passed':serial==expected}
    (a.out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    for i,(name,_,_,_) in enumerate(cases):
        if serial[i:i+1] != expected[i:i+1]:
            raise SystemExit(f'FAIL bootstrap: {name}: expected {expected[i:i+1]!r}, got {serial[i:i+1]!r}')
    if serial != expected:
        raise SystemExit('FAIL bootstrap: missing terminator or unexpected output')
    print(f'PASS bootstrap: {len(cases)} SCI cases on AArch64 QEMU')
