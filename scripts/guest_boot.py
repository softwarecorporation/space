"""Boot a packed Space image in QEMU over a serial socket pair, and read its boot table."""
import socket
import subprocess
import time

IMAGE_BASE = 0x100000
BOOT_MAGIC = 0x5350414345424F4F
HANDOFF_OFFSET = 0xF00
TIMEOUT = 20


def boot_kinds(image):
    """The boot record kinds of a packed image, read from its boot table."""
    data = image.read_bytes()
    table = int.from_bytes(data[HANDOFF_OFFSET:HANDOFF_OFFSET + 8], 'little') - IMAGE_BASE
    if table < 0 or table + 16 > len(data) or int.from_bytes(data[table:table + 8], 'little') != BOOT_MAGIC:
        raise RuntimeError(f'{image.name}: boot table not found')
    count = int.from_bytes(data[table + 8:table + 16], 'little')
    if table + 16 + count * 32 > len(data):
        raise RuntimeError(f'{image.name}: boot table runs past the end of the image')
    return [int.from_bytes(data[table + 16 + index * 32:table + 24 + index * 32], 'little')
            for index in range(count)]


class Boot:
    """One QEMU boot reached over a serial socket; its serial log is kept."""

    def __init__(self, image, out, name):
        self.log = bytearray()
        self.name = name
        self.serial = None
        self.guest = None
        self.process = None
        # A socket pair handed to QEMU needs no filesystem socket, whose path length is limited.
        self.serial, self.guest = socket.socketpair()
        command = ['qemu-system-x86_64', '-kernel', str(image), '-m', '512M', '-display', 'none',
                   '-no-reboot', '-chardev', f'socket,id=guest,fd={self.guest.fileno()}',
                   '-serial', 'chardev:guest']
        self.qlog = (out / (name + '.qemu.log')).open('w')
        try:
            self.process = subprocess.Popen(command, stdout=self.qlog, stderr=subprocess.STDOUT,
                                            pass_fds=(self.guest.fileno(),))
            self.guest.close()
            self.serial.settimeout(.1)
            self.wait(b'space interactive shell')
            # Consume the first prompt, so a later wait cannot mistake it for a command's end.
            self.wait(b'space> ')
        except BaseException:
            self.close()
            raise

    def wait(self, marker, start=0):
        """Return the offset of `marker` in the log, after reading until it appears."""
        deadline = time.monotonic() + TIMEOUT
        while time.monotonic() < deadline:
            if marker in self.log[start:]:
                return self.log.index(marker, start)
            if b'CPU EXCEPTION' in self.log[start:] or b'nanokernel fault' in self.log[start:]:
                raise RuntimeError(f'guest fault in {self.name}; see {self.name}.log')
            try:
                data = self.serial.recv(65536)
                if not data:
                    raise RuntimeError(f'serial connection closed in {self.name}')
                self.log.extend(data)
            except socket.timeout:
                if self.process.poll() is not None:
                    raise RuntimeError(f'QEMU exited early in {self.name}; see {self.name}.qemu.log')
        raise RuntimeError(f'timed out in {self.name} waiting for {marker!r}')

    def send(self, data):
        start = len(self.log)
        self.serial.sendall(data)
        return start

    def command(self, text, done):
        """Send one shell command and wait for the end of its last output line."""
        start = self.send(text.encode() + b'\n')
        self.wait(b'\n', self.wait(done, start))
        return start

    def lines(self, start, prefix=b'calc: '):
        return [line.rstrip(b'\r') for line in bytes(self.log[start:]).split(b'\n')
                if line.startswith(prefix)]

    def halt(self):
        self.command('halt', b'halting on request')

    def close(self):
        for handle in (self.serial, self.guest):
            if handle is not None:
                handle.close()
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.qlog.close()
