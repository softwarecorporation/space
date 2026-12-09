"""Create unsigned XAR v1 reader inputs; no SDK needed."""
import hashlib
import struct
import sys
import zlib
from pathlib import Path


def archive(entries, subdocs='', stored=()):
    # XAR v1 stores the SHA-1 of the compressed XML at heap offset 0.
    heap = bytearray()
    files = []
    for i, (name, data) in enumerate(entries, 1):
        if data is None:
            files.append(f'<file id="{i}"><name>{name}</name><type>file</type></file>')
            continue
        compressed = data if name in stored else zlib.compress(data)
        encoding = 'application/octet-stream' if name in stored else 'application/x-gzip'
        files.append(f'''  <file id="{i}">
   <name>{name}</name>
   <type>file</type>
   <mode>0644</mode>
   <data>
    <length>{len(compressed)}</length>
    <offset>{20 + len(heap)}</offset>
    <size>{len(data)}</size>
    <encoding style="{encoding}"/>
    <archived-checksum style="sha1">{hashlib.sha1(compressed).hexdigest()}</archived-checksum>
    <extracted-checksum style="sha1">{hashlib.sha1(data).hexdigest()}</extracted-checksum>
   </data>
  </file>''')
        heap.extend(compressed)
    toc = ('<?xml version="1.0" encoding="UTF-8"?>\n<xar>\n' + subdocs + ' <toc>\n'
           '  <checksum style="sha1"><offset>0</offset><size>20</size></checksum>\n'
           + '\n'.join(files) + '\n </toc>\n</xar>\n').encode('ascii')
    compressed = zlib.compress(toc)
    header = struct.pack('>4sHHQQI', b'xar!', 28, 1, len(compressed), len(toc), 1)
    digest_offset = len(header) + len(compressed)
    return header + compressed + hashlib.sha1(compressed).digest() + heap, digest_offset


out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
entries = [('Greeting', b'Space archive reader\n')]
good, offset = archive(entries)
(out / 'Good.xar').write_bytes(good)
bad = bytearray(good)
bad[offset] ^= 1
(out / 'BadTOC.xar').write_bytes(bad)
entries = entries + [('Reply', b'Ack\n')]
pair, _ = archive(entries)
(out / 'Pair.xar').write_bytes(pair)
metadata = ''' <subdoc subdoc_name="catalog">
  <title>Correspondence</title>
  <language>English</language>
 </subdoc>
 <subdoc subdoc_name="edition">
  <title>Spring</title>
  <year>2026</year>
 </subdoc>
'''
(out / 'Metadata.xar').write_bytes(archive(entries, metadata)[0])
nested = metadata.replace('<year>2026</year>', '<year><number>2026</number></year>')
(out / 'Nested.xar').write_bytes(archive(entries, nested)[0])
for node in ('main', 'worker'):
    subdoc = f' <subdoc subdoc_name="feed"><document>&lt;feed&gt;&lt;{node}/&gt;&lt;/feed&gt;</document></subdoc>\n'
    (out / f'{node}.xar').write_bytes(archive(entries, subdoc)[0])

(out / 'Extract.xar').write_bytes(archive([
    ('Boundary', bytes(range(256)) * 16), ('Stored', b'a\0b\xff'),
    ('Empty', None), ('Oversize', b'x' * 4097),
], stored={'Stored'})[0])
