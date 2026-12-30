#!/usr/bin/env python3
"""Exercise channel syscall ownership and retirement with modeled transfers and IRQs."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
args = parser.parse_args()
core = Path(__file__).resolve().parents[1] / 'components/core'
syscall = (core / 'syscall.in').read_text()
declarations = '\n'.join(line for line in syscall.splitlines()
                         if line.startswith(('const SYS-CHAN-', 'var sys-chan-')))
functions = []
for text, names in [
    (syscall, re.findall(r'^fn (sys-chan-[\w-]+)\(', syscall, re.MULTILINE)),
    ((core / 'object.in').read_text(), ['cap-mint', 'cap-graph', 'cap-has-rights', 'cap-require', 'cap-revoke']),
    ((core / 'domain.in').read_text(), ['domain-release-slot']),
    ((core / 'channel.in').read_text(), ['chan-alloc', 'chan-heap-free', 'chan-new', 'chan-valid', 'chan-close']),
    ((core / 'sched.in').read_text(), ['thr-wait-init']),
]:
    for name in names:
        start = text.index('fn ' + name + '(')
        line = text[start:text.index('\n', start)]
        functions.append(line if line.endswith('}') else text[start:text.index('\n}', start) + 2])

source = 'var memory:[Int]=[' + ','.join(['0'] * 8192) + '];\n' + declarations + '''
var cap-table-base:Int=16;var cap-table-cap:Int=2;var cap-count:Int=0;
const DOMAIN-FREE=0;var domain-table:Int=64;var domain-current:Int=1;var current-cap:Int=-1;
var heap:Int=256;var chan-free-list:Int=0;
fn alloc(n:Int)->Int{let p=heap;heap+=n;return p;}
fn load64(p:Int)->Int{return memory[p/8];}
fn store64(p:Int,v:Int)->void{memory[p/8]=v;}

var flags:Int=512;var depth:Int=0;var bad-restore:Int=0;
fn irq-save()->Int{let saved=flags;flags=0;depth+=1;return saved;}
fn irq-restore(enabled:Int)->void{
 if depth<=0 || flags!=0 || (depth>1 && enabled!=0){bad-restore=1;}
 depth=depth - 1;flags=enabled;
}
fn unbalanced(expected:Int)->Bool{return flags!=expected || depth!=0 || bad-restore!=0;}

// The saved transfer consumes the syscall's interrupt state even on cancellation.
var actions:Int=0;var observed:Int=0;var sent:Int=0;var cancelled:Int=0;
fn thr-cancel-waits(queue:Int)->void{actions+=1;}
fn chan-send-saved(c:Int,msg:Int,enabled:Int)->Int{
 actions+=1;observed=c;sent=msg;irq-restore(enabled);return cancelled;
}
fn chan-recv-saved(c:Int,enabled:Int)->Int{
 actions+=1;observed=c;irq-restore(enabled);if cancelled!=0{return cancelled;}return 73;
}
''' + '\n'.join(functions) + '''
fn denied(handle:Int)->Int{
 let before=actions;let saved=flags;
 if sys-chan-send(handle,99)!=-1 || sys-chan-recv(handle)!=-1 || sys-chan-close(handle)!=-1{return 0;}
 if actions!=before || unbalanced(saved){return 0;}
 return 1;
}
fn main()->Int{
 let owner=cap-mint(77,cap-graph());let peer=cap-mint(77,cap-graph());
 current-cap=owner;
 let cold=heap;
 if sys-chan-create(0)!=0 || sys-chan-create(4097)!=0 || heap!=cold || unbalanced(512){return 1;}
 let first=sys-chan-create(2);
 if first<=0 || sys-chan-send(first,42)!=0 || sent!=42{return 2;}
 let raw=observed;observed=0;
 if first==raw || chan-valid(raw)!=1 || load64(raw)!=2 || denied(raw)==0{return 3;}
 if sys-chan-recv(first)!=73 || observed!=raw || unbalanced(512){return 4;}
 domain-current=2;
 if denied(first)==0{return 5;}
 domain-current=1;current-cap=peer;
 if denied(first)==0{return 6;}
 current-cap=owner;
 // Drop the graph right without retiring the handle, then restore it.
 let rights=cap-table-base+owner*16+8;
 store64(rights,1);
 if denied(first)==0 || sys-chan-create(2)!=0{return 7;}
 store64(rights,cap-graph());
 let before=actions;cancelled=-1;
 if sys-chan-send(first,12)!=-1 || sys-chan-recv(first)!=-1 || actions!=before+2 || unbalanced(512){return 8;}
 cancelled=0;
 if sys-chan-close(first)!=0 || chan-valid(raw)!=0 || denied(first)==0 || unbalanced(512){return 9;}

 flags=0;
 let second=sys-chan-create(2);
 if second<=0 || second==first || denied(first)==0 || sys-chan-send(second,31)!=0 || observed!=raw{return 10;}
 if chan-valid(raw)!=1 || sys-chan-recv(second)!=73 || unbalanced(0){return 11;}
 flags=512;
 // One grant spans two domains. Revoking it must spare the peer's identical grant.
 domain-current=2;
 let shared=sys-chan-create(2);
 if shared<=0 || sys-chan-send(shared,32)!=0 || observed==raw || chan-valid(observed)!=1{return 12;}
 let shared-ring=observed;
 current-cap=peer;
 let survivor=sys-chan-create(2);
 if cap-revoke(owner)!=0 || chan-valid(raw)!=0 || chan-valid(shared-ring)!=0{return 13;}
 if sys-chan-send(survivor,33)!=0 || chan-valid(observed)!=1 || unbalanced(512){return 14;}
 let survivor-ring=observed;
 current-cap=owner;
 if denied(shared)==0 || sys-chan-create(2)!=0{return 15;}
 domain-current=1;
 if denied(second)==0{return 16;}

 current-cap=peer;
 let keep=sys-chan-create(2);
 domain-current=0;domain-release-slot(2);
 domain-current=2;
 if denied(survivor)==0 || chan-valid(survivor-ring)!=0{return 17;}
 domain-current=1;
 if sys-chan-send(keep,34)!=0 || unbalanced(512){return 18;}
 for i in 1..SYS-CHAN-LIMIT {if sys-chan-create(1)<=0{return 19;}}
 let mark=heap;
 if sys-chan-create(2)!=0 || heap!=mark || sys-chan-close(keep)!=0{return 20;}
 let last=sys-chan-create(4096);
 if last<=0 || denied(keep)==0 || sys-chan-send(last,35)!=0 || load64(observed)!=4096{return 21;}
 // Force a backing close failure, distinct from a denied handle.
 if chan-close(observed)!=0 || sys-chan-close(last)!=-1 || denied(last)==0{return 22;}
 sys-chan-next=0x7FFFFFFFFFFFFFFF;
 if sys-chan-create(2)!=0 || unbalanced(512){return 23;}
 return 42;
}
'''
with tempfile.TemporaryDirectory(prefix='space-channel-authority-') as temporary:
    path = Path(temporary) / 'test.in'
    path.write_text(source)
    for profile in ('default', 'lean', 'harden'):
        run = subprocess.run([args.compiler, 'compile', '--path', str(path), '--target', 'jit',
                              '--profile', profile, '--out', str(Path(temporary) / 'out'), '--json'],
                             capture_output=True, text=True, timeout=30)
        try:
            report = json.loads(run.stdout)
        except ValueError:
            raise SystemExit(f'FAIL {profile}: {run.stdout}\n{run.stderr}')
        if run.returncode or not report.get('success') or report.get('eval_result') != {'Int': 42}:
            raise SystemExit(f'FAIL {profile}: {run.stdout}\n{run.stderr}')
        print(f'PASS {profile}: channel ownership, retirement, capacity, errors and IRQ balance')
