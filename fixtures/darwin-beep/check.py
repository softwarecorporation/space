"""Test real SDK calls in one VM, inspect the gate and record pcspk PCM."""
import asyncio
import json
from pathlib import Path
import re
import sys
import wave
from array import array


async def run(image, out):
    qmp = out / 'monitor.sock'
    wav = out / 'speaker.wav'
    vm = await asyncio.create_subprocess_exec(
        'qemu-system-x86_64', '-cpu', 'Nehalem,+rdrand', '-m', '512M',
        '-display', 'none', '-nodefaults', '-serial', 'stdio', '-no-reboot',
        '-kernel', str(image), '-qmp', f'unix:{qmp},server=on,wait=off',
        '-machine', 'pc,pcspk-audiodev=alert', '-audiodev',
        f'wav,id=alert,path={wav},out.channels=1,out.frequency=44100',
        stdin=-1, stdout=-1)
    try:
        async def prompt():
            return await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 15)

        await prompt()
        reader, writer = await asyncio.open_unix_connection(qmp)
        await reader.readline()

        async def monitor(command, **args):
            writer.write(json.dumps({'execute': command, 'arguments': args}).encode() + b'\n')
            while True:
                reply = json.loads(await asyncio.wait_for(reader.readline(), 5))
                if 'event' not in reply:
                    return reply['return']

        async def gate():
            state = await monitor('human-monitor-command', **{'command-line': 'i /b 0x61'})
            return int(re.search(r'= 0x([0-9a-fA-F]+)', state)[1], 16) & 3

        await monitor('qmp_capabilities')
        for args, status, pulses in [('beep denied', 0, 0), ('--alert beep twice', 0, 2),
                                     ('beep denied', 0, 0), ('--alert beep worker', 0, 1),
                                     ('--alert beep fault', -1, 1), ('beep denied', 0, 0)]:
            states = [await gate()]
            vm.stdin.write(f'darwinrun {args}\n'.encode())
            done = asyncio.create_task(prompt())
            while not done.done():
                value = await gate()
                if value != states[-1]:
                    states.append(value)
                await asyncio.sleep(.004)
            reply = (await done).decode()
            assert f'darwin: process exit {status}\n' in reply, reply
            expected = [0] + [3, 0] * pulses
            assert states == expected and await gate() == 0, (args, states)
            print(f'{args}: exit {status}; speaker gate {states}', flush=True)
        await monitor('quit')
        await asyncio.wait_for(vm.wait(), 5)
        writer.close()
    finally:
        if vm.returncode is None:
            vm.terminate()
            await vm.wait()
    with wave.open(str(wav)) as audio:
        assert (audio.getnchannels(), audio.getsampwidth()) == (1, 2)
        rate = audio.getframerate()
        pcm = array('h', audio.readframes(audio.getnframes()))
    if sys.byteorder != 'little':
        pcm.byteswap()
    # QEMU's WAV backend may omit idle wall time between active voices. Count
    # sounding samples and waveform cycles, not total file duration.
    active = [i for i, v in enumerate(pcm) if abs(v) > 300]
    assert active, 'no audible samples'
    seconds = len(active) / rate
    transitions = sum((pcm[i] > 0) != (pcm[i - 1] > 0) for i in active if i)
    hz = transitions / (2 * seconds)
    print(f'{len(pcm)} PCM frames; {seconds:.4f} s audible in four pulses; {hz:.1f} Hz')
    assert .36 < seconds < .56 and 825 < hz < 940


if __name__ == '__main__':
    asyncio.run(run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()))
