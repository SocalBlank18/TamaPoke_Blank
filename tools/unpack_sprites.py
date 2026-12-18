#!/usr/bin/env python3
"""Unpacks the web installer's sprite packs (web/*.pak) into loose files.

    python3 tools/unpack_sprites.py OUT_DIR [PAK ...]

With no PAK it takes every web/*.pak. OUT_DIR gets a mons/ folder laid out the
way the SD card wants it, so copying OUT_DIR/mons to the card's root is the same
as loading the sprites over USB. CI uses it to give sprite_test real sprites.

Every file is checked: a known header, a sane name, and the same bytes wherever
two packs share a file (thumbs.bin is in all of them).
"""
import glob, hashlib, os, re, struct, sys


def unpack(pak, out, seen):
    d = open(pak, 'rb').read()
    if d[:4] != b'TPAK':
        sys.exit(f'{pak}: not a sprite pack')
    n = struct.unpack_from('<H', d, 4)[0]
    o, entries = 6, []
    for _ in range(n):
        k = d[o]
        name = d[o + 1:o + 1 + k].decode()
        o += 1 + k
        entries.append((name, struct.unpack_from('<I', d, o)[0]))
        o += 4
    for name, size in entries:
        if not re.fullmatch(r'mons/[a-z0-9]+\.bin', name):
            sys.exit(f'{pak}: unexpected file name {name!r}')
        b = d[o:o + size]
        o += size
        if len(b) != size:
            sys.exit(f'{pak}: truncated at {name}')
        if b[:4] != (b'TPTH' if 'thumbs' in name else b'TPK2'):
            sys.exit(f'{pak}: {name} has the wrong header')
        h = hashlib.sha256(b).digest()
        if seen.setdefault(name, h) != h:
            sys.exit(f'{pak}: {name} differs from another pack')
        with open(os.path.join(out, name), 'wb') as f:
            f.write(b)
    if o != len(d):
        sys.exit(f'{pak}: {len(d) - o} bytes left over')
    return n


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    paks = sys.argv[2:] or sorted(glob.glob(os.path.join(root, 'web', '*.pak')))
    if not paks:
        sys.exit('no .pak files found')
    os.makedirs(os.path.join(out, 'mons'), exist_ok=True)
    seen = {}
    for p in paks:
        print(f'{os.path.basename(p)}: {unpack(p, out, seen)} files')
    print(f'{len(seen)} files in {os.path.join(out, "mons")}')


if __name__ == '__main__':
    main()
