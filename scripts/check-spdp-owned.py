#!/usr/bin/env python3
"""Compile the production owned-surface path and run it as a native executable."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def function(source, name):
    start = source.index('fn ' + name + '(')
    return source[start:source.index('\n}', start) + 2]


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
display = (root / 'components/display/display.in').read_text()
source = f'import "{root}/protocol/display.in"\nimport "{root}/components/display/display-spdp-owned.in"\n'
source += function((root / 'components/display/display-spdp.in').read_text(), 'dsp-buffer-fits')
source += '\n' + function(display, 'fb-put-pixel')
caps = (root / 'components/core/object.in').read_text()
for name in ('cap-check', 'cap-has-rights', 'cap-revoke'):
    source += '\n' + function(caps, name)
source += '\n' + '\n'.join(line for line in caps.splitlines() if line.startswith(('fn cap-memory()', 'fn cap-display()')))
source += '\nvar memory:[Int]=[' + ','.join(['0'] * 128) + '];\n' + '''
var cap-count:Int=1; var cap-table-base:Int=16; var active:Int=0;
fn domain-get-current()->Int{return active;}
fn irq-save()->Int{return 0;}
fn irq-restore(flags:Int)->Void{return;}
fn sys-chan-retire(owner:Int,grant:Int)->Void{return;}
fn load64(p:Int)->Int{return memory[p/4];}
fn store64(p:Int,v:Int)->Void{memory[p/4]=v;}
var reads:Int=0;var writes:Int=0;
fn load32(p:Int)->Int{reads+=1;return memory[(p - 4096)/4+32];}
fn store32(p:Int,v:Int)->Void{writes+=1;memory[p/4]=v;}
var fb-ready:Int=1; var fb-addr:Int=256; var fb-width:Int=4; var fb-height:Int=4; var fb-pitch:Int=20;
var comp-render-dx:Int=0; var comp-render-dy:Int=0; var comp-clip-valid:Int=1;
var comp-clip-x0:Int=1; var comp-clip-x1:Int=4; var comp-clip-y0:Int=0; var comp-clip-y1:Int=4;
fn send(who:Int,gen:Int,obj:Int,op:Int,id:Int,arg:Int)->Int{
 return dsp-owned-frame(who,gen,obj,op,id,arg);
}
fn present(who:Int,gen:Int)->Int{return dsp-owned-present(who,gen,0,0);}
fn main()->Int{
 let who=31;store64(16,who);store64(24,4);
 if dsp-owned-register(who,0,4096,32,3,2)!=0{return 1;}
 store64(24,16);if dsp-owned-register(who,0,4096,32,3,2)!=0{return 2;}
 store64(24,20);
 if dsp-owned-register(29,0,4096,32,3,2)!=0{return 3;}
 active=1;if dsp-owned-register(who,0,4096,32,3,2)!=0{return 4;}active=0;
 if dsp-owned-register(who,0,4097,32,3,2)!=0 || dsp-owned-register(who,0,4096,23,3,2)!=0{return 5;}
 if dsp-owned-register(who,0,4096,32,-1,2)!=0 || dsp-owned-register(who,0,4096,32,3,65536)!=0{return 6;}
 if dsp-owned-register(who,0,0,32,3,2)!=0 || dsp-owned-register(who,0,4096,4097,3,2)!=0{return 27;}
 let gen=dsp-owned-register(who,0,4096,32,3,2);
 if gen<=0 || dsp-owned-register(who,0,4096,32,3,2)!=0{return 7;}
 if send(29,gen,2,0,0,0)!=0 || send(who,gen+1,2,0,0,0)!=0{return 8;}
 if send(who,gen,5,1,0,0)!=0 || send(who,gen,3,0,0,4096)!=0{return 9;}
 if send(who,gen,2,0,0,0)!=1 || send(who,gen,2,0,0,0)!=0{return 10;}
 if send(who,gen,5,1,1,0)!=0 || send(who,gen,5,1,0,1<<32)!=0{return 11;}
 if send(who,gen,5,1,0,12)!=0 || send(who,gen,5,1,0,2)!=0{return 12;}
 if send(who,gen,5,1,0,8)!=1 || send(who,gen,5,3,0,0)!=0{return 13;}
 if send(who,gen,5,2,0,0)!=0 || send(who,gen,5,2,0,(3<<48)|(1<<16)|1)!=0{return 14;}
 // Only local row 1 is damaged. Source has an 8-byte offset; clip drops column 0.
 let rect=(1<<32)|(3<<16)|1;
 memory[37]=50;memory[38]=0;memory[39]=52;
 for i in 0..20{memory[64+i]=99;}
 if send(who,gen,5,2,0,rect)!=1 || present(who,gen)!=0{return 15;}
 if send(who,gen,5,2,0,rect)!=0 || send(who,gen,5,1,0,0)!=0{return 28;}
 if send(who,gen,5,3,0,0)!=1 || present(29,gen)!=0{return 16;}
 active=1;if present(who,gen)!=0 || dsp-owned-close(who,gen)!=0{return 26;}active=0;
 if reads!=0 || writes!=0 || send(who,gen,5,3,0,0)!=0{return 29;}
 if present(who,gen)!=1{return 17;}
 for i in 0..20{let want=99;if i==6{want=0;}if i==7{want=52;}if memory[64+i]!=want{return 18;}}
 if present(who,gen)!=0 || send(who,gen,5,3,0,0)!=0{return 19;}
 if send(who,gen,5,2,0,rect)!=1 || send(who,gen,5,3,0,0)!=1{return 20;}
 cap-revoke(0);
 if present(who,gen)!=0 || send(who,gen,5,4,0,0)!=0{return 21;}
 if dsp-owned-close(29,gen)!=0 || dsp-owned-close(who,gen)!=1 || dsp-owned-close(who,gen)!=0{return 22;}
 store64(16,who);store64(24,20);
 let next=dsp-owned-register(who,0,4096,32,3,2);
 if next<=gen || send(who,gen,2,0,0,0)!=0 || dsp-owned-close(who,gen)!=0{return 23;}
 if send(who,next,2,0,0,0)!=1 || send(who,next,5,4,0,0)!=1{return 24;}
 if send(who,next,5,1,0,0)!=0 || present(who,next)!=0{return 25;}
 let last=dsp-owned-register(who,0,4096,4096,32,32);
 if last<=next || send(who,last,3,1,1,0)!=0 || send(who,last,3,1,0,0)!=1{return 30;}
 if send(who,last,2,0,0,0)!=0 || reads!=3 || writes!=2{return 31;}
 return 42;
}
'''
with tempfile.TemporaryDirectory(prefix='space-spdp-owned-') as directory:
    path = Path(directory) / 'owned.in'
    path.write_text(source)
    for profile in ('default', 'lean', 'harden'):
        exe = Path(directory) / profile
        subprocess.run([args.compiler, 'compile', '--path', str(path), '--target', 'native',
                        '--profile', profile, '--out', str(exe)], check=True, timeout=60)
        result = subprocess.run([str(exe)], timeout=15)
        if result.returncode != 42:
            raise AssertionError(f'{profile}: native check returned {result.returncode}')
        print(f'PASS {profile}: granted damage pixels, clipped bounds, wrong/stale owner and revocation')
