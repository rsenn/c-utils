#!/usr/bin/env python3
"""Unpack the files of an .msi package without running its installer.

usage: msi-extract.py PACKAGE.msi OUTDIR

The directory layout comes from the File, Component and Directory tables.
Cabinets are taken from the package itself or from the files beside it.
Needs 7z and cabextract. Registry entries and custom actions are ignored.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def load_strings(streams):
    pool = read(os.path.join(streams, '!_StringPool'))
    data = read(os.path.join(streams, '!_StringData'))
    words = struct.unpack('<%dH' % (len(pool) // 2), pool)
    ref_size = 3 if words[1] & 0x8000 else 2
    codepage = words[0] or 1252
    strings, i, pos = [''], 2, 0
    while i + 1 < len(words):
        length, refs = words[i], words[i + 1]
        i += 2
        if length == 0 and refs:  # string of 64 KiB or more
            length = words[i] | words[i + 1] << 16
            i += 2
        strings.append(data[pos:pos + length].decode('cp%d' % codepage, 'replace'))
        pos += length
    return strings, ref_size


def column_width(kind, ref_size):
    if kind & 0x800:
        return 2 if kind & ~0x1000 == 0x900 else ref_size
    return 4 if kind & 0xff == 4 else 2


def decode(raw, widths):
    """Split the column-major table data into rows of unsigned numbers."""
    count = len(raw) // sum(widths)
    columns, pos = [], 0
    for w in widths:
        columns.append([int.from_bytes(raw[pos + n * w:pos + (n + 1) * w], 'little') for n in range(count)])
        pos += count * w
    return list(zip(*columns))


class Database:
    def __init__(self, streams):
        self.streams = streams
        self.strings, self.ref_size = load_strings(streams)
        self.columns = {}
        raw = read(os.path.join(streams, '!_Columns'))
        for table, number, name, kind in decode(raw, [self.ref_size, 2, self.ref_size, 2]):
            self.columns.setdefault(self.strings[table], []).append((number & 0x7fff, self.strings[name], kind & 0x7fff))

    def rows(self, table):
        path = os.path.join(self.streams, '!' + table)
        if table not in self.columns or not os.path.exists(path):
            return []
        cols = sorted(self.columns[table])
        out = []
        for row in decode(read(path), [column_width(k, self.ref_size) for _, _, k in cols]):
            item = {}
            for (_, name, kind), value in zip(cols, row):
                if kind & 0x800:
                    item[name] = self.strings[value] if kind & ~0x1000 != 0x900 else value
                else:
                    item[name] = value - (0x80000000 if kind & 0xff == 4 else 0x8000) if value else None
            out.append(item)
        return out


def target_name(value):
    """'short|long' -> long"""
    return value.split('|')[-1]


def extract(msi, outdir):
    with tempfile.TemporaryDirectory() as tmp:
        streams = os.path.join(tmp, 'streams')
        subprocess.run(['7z', 'x', '-tCompound', '-y', '-o' + streams, msi], check=True, stdout=subprocess.DEVNULL)
        db = Database(streams)
        dirs = {r['Directory']: r for r in db.rows('Directory')}

        def dir_path(key, seen=()):
            row = dirs.get(key)
            if row is None or key == 'TARGETDIR' or key in seen:
                return []
            parent = row['Directory_Parent']
            name = target_name(row['DefaultDir'].split(':')[0])
            here = [] if name == '.' else [name]
            if not parent or parent == key:
                return []
            # predefined folders such as ProgramFilesFolder keep their key
            if parent == 'TARGETDIR' and (key.endswith('Folder') or name == 'SourceDir'):
                here = [key]
            return dir_path(parent, seen + (key,)) + here

        components = {r['Component']: r['Directory_'] for r in db.rows('Component')}
        cabs = os.path.join(tmp, 'cabs')
        os.mkdir(cabs)
        base = os.path.dirname(os.path.abspath(msi))
        beside = {n.lower(): os.path.join(base, n) for n in os.listdir(base)}

        for media in db.rows('Media'):
            cab = media.get('Cabinet')
            if not cab:
                continue
            path = os.path.join(streams, cab[1:]) if cab.startswith('#') else beside.get(cab.lower())
            if path is None or not os.path.exists(path):
                print('msi-extract: missing cabinet %s' % cab, file=sys.stderr)
                continue
            subprocess.run(['cabextract', '-q', '-d', cabs, path], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        done = missing = 0
        root = os.path.abspath(outdir)
        for f in db.rows('File'):
            source = os.path.join(cabs, f['File'])
            parts = dir_path(components.get(f['Component_'], '')) + [target_name(f['FileName'])]
            dest = os.path.normpath(os.path.join(root, *parts))
            if not dest.startswith(root + os.sep):
                sys.exit('msi-extract: path leaves the output directory: %s' % dest)
            if not os.path.isfile(source):
                missing += 1
                continue
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            shutil.copyfile(source, dest)
            done += 1
        print('%s: %d files, %d not in any cabinet' % (os.path.basename(msi), done, missing))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    extract(sys.argv[1], sys.argv[2])
