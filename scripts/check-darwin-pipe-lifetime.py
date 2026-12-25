#!/usr/bin/env python3
"""Execute actual Darwin pipe functions with isolated VFS/memory services.

This checks translator descriptor ownership, not hardware or scheduler behavior.
Select an existing compiler explicitly; no compiler build is performed.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
text = (root / 'components/darwin/darwin.in').read_text()
names = ['darwin-pipe-table-init', 'darwin-fd-is-pipe', 'darwin-pipe-slot',
         'darwin-pipe-end', 'darwin-pipe-release', 'darwin-sys-close',
         'darwin-pipe-write', 'darwin-pipe-read', 'darwin-sys-dup',
         'darwin-sys-dup2', 'darwin-sys-pipe', 'darwin-sys-lseek', 'darwin-sys-fcntl']
if 'fn darwin-pipe-retain(' in text:
    names.append('darwin-pipe-retain')
functions = []
for name in names:
    start = text.index('fn ' + name + '(')
    following = re.search(r'\nfn ', text[start + 3:])
    end = start + 3 + following.start() if following else len(text)
    functions.append(text[start:end])
source = '\n'.join(line for line in text.splitlines()
                   if line.startswith('const DARWIN-'))
source += '\nvar heap:[Int]=[' + ','.join(['0'] * 32768) + '];\n'
source += '''
const VFS-MAX-FDS=16;
const heap-end=32768;
var heap-next:Int=8;
var darwin-pipe-table:Int=0;
var darwin-fd-cloexec:Int=0;
var vfs-fd-table:Int=0;
var seek-calls:Int=0;
fn vfs-lseek(fd:Int,offset:Int,whence:Int)->Int{seek-calls+=1;return 17;}
fn alloc(n:Int)->Int{let p=heap-next;heap-next+=n;return p;}
fn load64(p:Int)->Int{return heap[p];}
fn store64(p:Int,v:Int)->void{heap[p]=v;}
fn load32(p:Int)->Int{return heap[p];}
fn store32(p:Int,v:Int)->void{heap[p]=v;}
fn load8(p:Int)->Int{return heap[p];}
fn store8(p:Int,v:Int)->void{heap[p]=v;}
fn vfs-close(fd:Int)->Int{vfs-fd-clear(fd);return 0;}
var darwin-app-domain:Int=1;
fn darwin-app-byte(va:Int)->Int{if va>=24576 && va<32768{return va;}return 0;}
fn domain-page-flags(domain:Int,va:Int)->Int{if va<28672{return 7;}return 5;}
fn min(a:Int,b:Int)->Int{if a<b{return a;}return b;}
'''
bundle = (root / 'components/darwin/darwin-bundle-file.in').read_text()
start = bundle.index('fn darwin-buffer-mapped(')
source += bundle[start:bundle.index('\n}', start) + 2] + '\n'
source += (root / 'components/darwin/darwin-linked-pipe.in').read_text().split('\n', 1)[1]
vfs = (root / 'components/storage/vfs.in').read_text()
record_start = vfs.index("struct VfsStreamPair {")
source += "\n" + vfs[record_start : vfs.index("\n}", record_start) + 2] + "\n"
for name in ('vfs-init', 'vfs-fd-valid', 'vfs-fd-clear', 'vfs-fd-alloc', 'vfs-fd-open-file', 'vfs-fd-table-alloc'):
    start = vfs.index('fn ' + name + '(')
    following = re.search(r'\nfn ', vfs[start + 3:])
    end = start + 3 + following.start() if following else len(vfs)
    functions.append(vfs[start:end])
# Extract real stream guards/lifetime dependencies; this fixture still creates only tag2 pipes.
source += '\nconst VFS-O-RDONLY=0;\nconst VFS-O-WRONLY=1;\nconst VFS-O-RDWR=2;\n' + '\n'.join(
    line for line in vfs.splitlines()
    if line.startswith(('const VFS-FD-STREAM', 'const VFS-STREAM-', 'var vfs-stream-'))
) + '\n'
for name in ('vfs-stream-pair-valid', 'vfs-stream-valid', 'vfs-stream-release',
             'vfs-stream-retain', 'vfs-stream-publish', 'vfs-stream-dup'):
    start = vfs.index('fn ' + name + '(')
    following = re.search(r'\nfn ', vfs[start + 3:])
    end = start + 3 + following.start() if following else len(vfs)
    functions.append(vfs[start:end])
source += '\n'.join(functions) + '''
fn pipe-seek-preserved(fd:Int)->Int{
 let row=vfs-fd-table+fd*32;
 let slot=load64(row+8);let end=load64(row+16);
 let base=darwin-pipe-table+slot*DARWIN-PIPE-SLOT;
 let buffer=load64(base+DARWIN-PIPE-OFF-BUF);
 let head=load64(base+DARWIN-PIPE-OFF-HEAD);
 let count=load64(base+DARWIN-PIPE-OFF-COUNT);
 let readers=load64(base+DARWIN-PIPE-OFF-ROPEN);
 let writers=load64(base+DARWIN-PIPE-OFF-WOPEN);
 let whence=0;
 while whence<3{
  if darwin-sys-lseek(fd,42,whence)!=DARWIN-ESPIPE{return 0;}
  if seek-calls!=0 || load64(row+8)!=slot || load64(row+16)!=end{return 0;}
  if load64(base+DARWIN-PIPE-OFF-BUF)!=buffer || load64(base+DARWIN-PIPE-OFF-HEAD)!=head{return 0;}
  if load64(base+DARWIN-PIPE-OFF-COUNT)!=count || load8(buffer+head)!=42{return 0;}
  if load64(base+DARWIN-PIPE-OFF-ROPEN)!=readers || load64(base+DARWIN-PIPE-OFF-WOPEN)!=writers{return 0;}
  whence+=1;
 }
 return 1;
}
fn linked-pipe-lifetime(pair:Int)->Int{
 // Hold an unrelated descriptor whose number collides with the first guest fd.
 let foreign=vfs-fd-table+5*32;store64(foreign,111);
 if darwin-linked-pipe-close(5)!=DARWIN-EBADF{return 20;}
 if darwin-linked-pipe-fcntl(5,DARWIN-F-SETFD,1)!=DARWIN-EBADF{return 40;}
 let used=0;
 for pass in 0..3{
  for i in 0..4{
   if darwin-bundle-pipe(pair)!=0{return 46;}
   let r=load32(pair);let w=load32(pair+4);
   if r!=5+2*i || w!=r+1{return 21;}
   if darwin-linked-pipe-fcntl(r,DARWIN-F-GETFD,0)!=0{return 41;}
   if darwin-linked-pipe-fcntl(r,DARWIN-F-SETFD,1)!=0{return 42;}
   if darwin-sys-fcntl(5,DARWIN-F-GETFD,0)!=0{return 43;}
   if darwin-linked-pipe-fcntl(w,DARWIN-F-SETFL,12)!=DARWIN-EINVAL{return 44;}
   if darwin-linked-pipe-fcntl(w,DARWIN-F-GETFL,0)!=5{return 45;}
   if darwin-linked-pipe-io(r,24576,1,0)!=DARWIN-EAGAIN{return 22;}
   store8(24576,99);
   if darwin-linked-pipe-io(w,24576,1,1)!=1{return 23;}
   if darwin-linked-pipe-io(r,28671,2,0)!=DARWIN-EFAULT{return 24;}
   if darwin-linked-pipe-io(r,24577,1,0)!=1 || load8(24577)!=99{return 25;}
   if darwin-linked-pipe-io(w,32767,2,1)!=DARWIN-EFAULT{return 26;}
  }
  if darwin-bundle-pipe(pair)!=-24{return 27;}
  if pass==0{used=heap-next;}else if used!=heap-next{return 28;}
  for i in 0..4{
   let r=5+2*i;let w=r+1;
   if darwin-linked-pipe-close(w)!=0{return 29;}
   if darwin-linked-pipe-io(r,24577,1,0)!=0{return 30;}
   if darwin-linked-pipe-close(r)!=0{return 31;}
  }
  if load64(foreign)!=111{return 32;}
 }
 vfs-fd-clear(5);return 0;
}
fn main()->Int{
 vfs-fd-table-alloc();
 let pair=alloc(8);if darwin-sys-pipe(pair)!=0{return 1;}
 let r=load32(pair);let w=load32(pair+4);let idx=darwin-pipe-slot(r);
 let r2=darwin-sys-dup(r);let w2=darwin-sys-dup(w);
 if r2<0 || w2<0{return 2;}
 let probe=alloc(1);store8(probe,42);
 if darwin-pipe-write(w,probe,1)!=1{return 15;}
 if pipe-seek-preserved(r)!=1 || pipe-seek-preserved(w)!=1 || pipe-seek-preserved(r2)!=1 || pipe-seek-preserved(w2)!=1{return 16;}
 if darwin-pipe-read(r,probe,1)!=1 || load8(probe)!=42{return 17;}
 // Non-pipe inputs remain owned by VFS validation/seek handling.
 if darwin-sys-lseek(99,0,0)!=17 || seek-calls!=1{return 18;}
 seek-calls=0;

 darwin-sys-close(r);darwin-sys-close(w);
 let bytes=alloc(1);store8(bytes,42);
 if darwin-pipe-write(w2,bytes,1)!=1{return 3;}
 if darwin-pipe-read(r2,bytes,1)!=1 || load8(bytes)!=42{return 4;}
 // Replace another descriptor to the same endpoint, then close the source.
 let r3=darwin-sys-dup(r2);
 if darwin-sys-dup2(r2,r3)!=r3{return 5;}
 if darwin-sys-dup2(r2,r2)!=r2{return 6;}
 darwin-sys-close(r2);
 if darwin-pipe-write(w2,bytes,1)!=1{return 7;}
 if darwin-pipe-read(r3,bytes,1)!=1{return 8;}
 // Replacing the final reader with a writer must release only the reader.
 if darwin-sys-dup2(w2,r3)!=r3{return 9;}
 darwin-sys-close(w2);
 if load64(darwin-pipe-table+idx*DARWIN-PIPE-SLOT+DARWIN-PIPE-OFF-USED)!=1{return 10;}
 darwin-sys-close(r3);
 if load64(darwin-pipe-table+idx*DARWIN-PIPE-SLOT+DARWIN-PIPE-OFF-USED)!=0{return 11;}
 if darwin-sys-pipe(pair)!=0 || darwin-pipe-slot(load32(pair))!=idx{return 12;}
 darwin-sys-close(load32(pair));darwin-sys-close(load32(pair+4));
 let linked=linked-pipe-lifetime(pair);if linked!=0{return linked;}
 // Only one free descriptor: writer allocation must undo reader reservation.
 let fd=3;while fd<15{store64(vfs-fd-table+fd*32,0);fd+=1;}
 if darwin-sys-pipe(pair)!=DARWIN-ENOMEM{return 13;}
 if vfs-fd-valid(15)!=0{return 14;}
 return 42;
}
'''
with tempfile.TemporaryDirectory(prefix='space-darwin-pipe-') as directory:
    path = Path(directory) / 'pipe.in'
    path.write_text(source)
    for profile in ('default', 'lean', 'harden'):
        run = subprocess.run([args.compiler, 'compile', '--path', str(path),
                              '--out', str(Path(directory) / 'out'), '--target',
                              'jit', '--entry', 'main', '--profile', profile,
                              '--json'], capture_output=True, text=True)
        report = json.loads(run.stdout)
        if not report.get('success') or report.get('eval_result') != {'Int': 42}:
            raise SystemExit(f'FAIL {profile}: {run.stdout}\n{run.stderr}')
        print(f'PASS {profile}: dup/seek/close, guest ownership and range refusal, four pipes, ring reuse without heap growth')
