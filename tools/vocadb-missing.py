#!/usr/bin/env python3
"""List the data that res/ lacks for the songs, concerts and costumes in src/.

Prints one line per gap, "json song 123", "picture song_pic_orig_123" or
"picture costume_pic_0123456789abcdef", and nothing when everything is there. It reads the C++ sources as text, so that
vocadb-data.yml can tell in seconds whether the scraper has to be built.

An entry it cannot read is an error (exit 1), never a silent skip.

Usage: tools/vocadb-missing.py [SOURCE_ROOT]
"""

import json
import re
import sys
from pathlib import Path

STRING = r'"(?:[^"\\]|\\.)*"'
OPT_STRING = rf'(?:nullopt|{STRING})'

SONG = re.compile(
    rf'\{{\s*{OPT_STRING}\s*,\s*{OPT_STRING}\s*,\s*(?P<name>{STRING})\s*,'
    rf'\s*(?P<singer>duet\([^)]*\)|\w+)\s*,\s*(?P<producer>{STRING})\s*'
    rf'(?:,\s*(?P<id>\d+|nullopt)\s*)?[,}}]')
CONCERT = re.compile(
    rf'\{{\s*\w+\s*,\s*(?P<name>{STRING})\s*,\s*\w+\s*,\s*\d+y/\d+/\d+\s*,'
    r'\s*(?:nullopt|\d+y/\d+/\d+)\s*(?:,\s*(?P<id>\d+|nullopt)\s*)?\}')

COSTUME = re.compile(
    rf'\{{\s*\w+\s*,\s*\w+\s*,\s*{STRING}\s*,\s*{STRING}\s*,\s*\w+\s*,'
    rf'\s*{STRING}\s*,\s*"(?P<url>[^"\\]*)"\s*\}}')

# The scraper's pic_key_filename_map
PICTURES = {
    'urlOriginal': 'orig',
    'urlSmallThumb': 'small_thumb',
    'urlThumb': 'thumb',
    'urlTinyThumb': 'tiny_thumb',
}


def table(path, start, end):
    """The text between two markers, without comments."""
    text = path.read_text(encoding='utf-8')
    if start not in text:
        sys.exit(f'{path}: cannot find "{start}"')
    text = text.split(start, 1)[1]
    # Strings are matched too, so that a // inside one is not a comment
    text = re.sub(rf'({STRING})|//[^\n]*|/\*.*?\*/',
                  lambda m: m[1] or '', text, flags=re.S)
    if end not in text:
        sys.exit(f'{path}: cannot find the end of the table')
    return text.split(end, 1)[0]


def entries(path, start, end, pattern):
    text = table(path, start, end)
    found = list(pattern.finditer(text))
    lines = re.findall(r'^\s*\{.*', text, re.M)
    if not found or len(found) != len(lines):
        read = {m[0].splitlines()[0].strip() for m in found}
        odd = [l.strip() for l in lines
               if not any(l.strip().startswith(r) for r in read)]
        sys.exit(f'{path}: read {len(found)} of {len(lines)} entries; '
                 'could not read:\n  ' + '\n  '.join(odd[:10]))
    return found


def missing(res, kind, prefix, vocadb_id):
    path = res / 'json' / f'{kind}_{vocadb_id}.json'
    if not path.exists():
        yield f'json {kind} {vocadb_id}'
        return
    pictures = json.loads(path.read_text(encoding='utf-8')).get('mainPicture') or {}
    for key, size in PICTURES.items():
        name = f'{prefix}_pic_{size}_{vocadb_id}'
        if pictures.get(key) and not (res / name).exists():
            yield f'picture {name}'


def costume_picture_key(url):
    """The same as in src/costumes.cppm"""
    key = 0xcbf29ce484222325
    for byte in url.encode():
        key = (key ^ byte) * 0x100000001b3 % 2**64
    return key


def main():
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent
    res = root / 'res'
    gaps = []

    songs = root / 'src/songs-table.cppm'
    for m in entries(songs, 'std::to_array<Song>({', '\n    });', SONG):
        if m['id'] in (None, 'nullopt'):
            # Same rule as the static_assert in songs-lookup.cpp
            if m['singer'] != 'NO_VIRTUAL_SINGER' and m['producer'] != '"Kodo"':
                sys.exit(f'{songs}: {m["name"]} has no VocaDB id')
            continue
        gaps += missing(res, 'song', 'song', int(m['id']))

    concerts = root / 'src/concerts-setlists.cpp'
    for m in entries(concerts, 'std::to_array<Concert>({', '\n    });', CONCERT):
        if m['id'] not in (None, 'nullopt'):
            gaps += missing(res, 'event', 'release_event', int(m['id']))

    costumes = root / 'src/costumes-table.cpp'
    generated = (root / 'src/gen/costume_pictures.cpp').read_text(encoding='utf-8')
    for m in entries(costumes, 'std::to_array<CostumeInfo>({', '\n});', COSTUME):
        name = f'costume_pic_{costume_picture_key(m["url"]):016x}'
        if m['url'] and not ((res / name).exists() and f'"{name}"' in generated):
            gaps.append(f'picture {name}')

    # Costumes may share a picture
    for gap in dict.fromkeys(gaps):
        print(gap)


if __name__ == '__main__':
    main()
