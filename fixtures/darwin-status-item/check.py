"""Drive an already packed SDK app; MODE is present or missing."""
import asyncio
from pathlib import Path
import sys


async def run(image, mode, log):
    vm = await asyncio.create_subprocess_exec('qemu-system-x86_64','-cpu','Nehalem','-m','512M','-kernel',image,
        '-vga','std','-no-reboot','-display','none','-monitor','none','-serial','stdio',
        stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
    transcript = bytearray()
    async def reply():
        s = await asyncio.wait_for(vm.stdout.readuntil(b'space> '),45)
        transcript.extend(s)
        return s.decode().replace('\r','')
    try:
        await reply()
        line = ('status: release icon 20x20 RGBA f2102034, template, menu, copied tooltip, highlight and removal; no presentation or seat'
                if mode=='present' else 'status: no image; item configuration and removal; no presentation or seat')
        for prefix, arg, result, rc in [('',mode,line,0),('--display-info ',mode,line,0),
                ('','show','status: requesting unavailable status presenter',127),('','popup','status: requesting unavailable menu tracking',127)]:
            command = f'darwinrun {prefix}StatusProbe {arg}'
            vm.stdin.write((command+'\n').encode()); output = await reply()
            print(output,flush=True)
            assert output==f'{command}\n{result}\ndarwin: process exit {rc}\nspace> ', output
    finally:
        Path(log).write_bytes(transcript)
        if vm.returncode is None: vm.kill()
        await vm.wait()


if __name__=='__main__': asyncio.run(run(*sys.argv[1:]))
