"""Packs the mod's files into the archive the game loads.

The game takes a mod as .big archives in a folder named by its -mod option; loose files there
are not read. This writes every file under Data/ beside this script into build/aizone.big, under
the path it has from the script's folder (Data\\INI\\Object\\...), which is the path the game
looks its own files up by.

Usage: python pack_mod.py
15-11-2026
"""
import os
import struct
import sys


def collect(root):
    """Answers (path inside the archive, bytes) for every file under root/Data."""
    files = []
    for folder, _, names in os.walk(os.path.join(root, 'Data')):
        for name in sorted(names):
            path = os.path.join(folder, name)
            inside = os.path.relpath(path, root).replace('/', '\\')
            with open(path, 'rb') as f:
                files.append((inside, f.read()))
    return sorted(files)


def pack(files):
    """Answers the bytes of a BIGF archive of the files.

    The header holds the archive's size, little-endian, then the count of files and the offset
    of the first file's bytes, big-endian; the table holds for each file its offset and size,
    big-endian, and its path ended by a zero.
    """
    table_size = sum(8 + len(inside) + 1 for inside, _ in files)
    offset = 16 + table_size
    table, body = b'', b''
    for inside, data in files:
        table += struct.pack('>II', offset + len(body), len(data)) + inside.encode('latin1') + b'\0'
        body += data
    head = b'BIGF' + struct.pack('<I', offset + len(body)) + struct.pack('>II', len(files), offset)
    return head + table + body


def main():
    root = os.path.dirname(os.path.abspath(__file__))
    files = collect(root)
    if not files:
        print('no files under', os.path.join(root, 'Data'))
        return 1
    os.makedirs(os.path.join(root, 'build'), exist_ok=True)
    target = os.path.join(root, 'build', 'aizone.big')
    with open(target, 'wb') as f:
        f.write(pack(files))
    print('packed %d files into %s' % (len(files), target))
    return 0


sys.exit(main())
