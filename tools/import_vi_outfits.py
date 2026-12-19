#!/usr/bin/env python3
"""Convert external wardrobe reference 4.3.1 Wardrobe JSON files into Aurora local profile records.
No game access, no live application. Invalid input fails without producing output.
"""
import argparse
import json
import math
from pathlib import Path


def uint(value, bits):
    if isinstance(value, str):
        value = int(value, 16 if value.lower().startswith('0x') else 10)
    if type(value) is not int or not 0 <= value < (1 << bits):
        raise ValueError(f'invalid uint{bits}: {value!r}')
    return value


def bounded(value, low, high):
    if type(value) not in (int, float) or not math.isfinite(value) or not low <= value <= high:
        raise ValueError(f'value outside [{low}, {high}]: {value!r}')
    return value


def quoted(value):
    if not isinstance(value, str) or not value.strip() or len(value.encode('utf-8')) > 96 or any(ord(c) < 32 or ord(c) == 127 for c in value):
        raise ValueError('invalid profile name')
    return json.dumps(value, ensure_ascii=False)


def convert(obj, fallback):
    if not isinstance(obj, dict):
        raise ValueError('expected outfit object')
    if not any(k in obj for k in ('outfit_handle', 'base_outfit_hash', 'items', 'model_hash64', 'granular_morphs')):
        raise ValueError('not a supported external wardrobe reference wardrobe outfit')
    name = obj.get('name', fallback)
    name_token = quoted(name)
    def u(key, bits=32, default=0):
        return uint(obj.get(key, default), bits)
    height = u('body_height_cm', 16)
    if height and not 120 <= height <= 240:
        raise ValueError('unsupported height; use 0 or 120–240 cm')
    outfit = u('base_outfit_hash') if 'base_outfit_hash' in obj else u('outfit_handle')
    if 'outfit_handle' in obj and 'base_outfit_hash' in obj and u('outfit_handle') != outfit:
        raise ValueError('conflicting base outfit hashes')
    fields = [u('model_hash64', 64), u('appearance_donor_hash64', 64), u('seed'), outfit,
              u('hair_color_primary'), u('hair_color_secondary'), u('metaped_type', 8, 255), height,
              bounded(obj.get('body_fat', 0), -1, 1), bounded(obj.get('body_muscle', 0), -.5, 1),
              bounded(obj.get('player_scale', 1), .45, 2)]
    parts = obj.get('items', [])
    morphs = obj.get('granular_morphs', [])
    if not isinstance(parts, list) or not isinstance(morphs, list) or len(parts) > 128 or len(morphs) > 128:
        raise ValueError('item or morph list exceeds 128 entries or is not a list')
    seen = set(); fields.append(len(parts))
    for part in parts:
        pair = (uint(part['item'], 32), uint(part['var'], 32))
        if not pair[0] or pair in seen:
            raise ValueError('zero or duplicate clothing entry')
        seen.add(pair); fields.extend(pair)
    seen.clear(); fields.append(len(morphs))
    for morph in morphs:
        expr = uint(morph['expr'], 32)
        if not expr or expr in seen:
            raise ValueError('zero or duplicate morph expression')
        seen.add(expr); fields.extend((expr, bounded(morph['val'], -2, 2.5)))
    return name, '"Local" ' + name_token + ' ' + ' '.join(map(str, fields))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('outfits', type=Path, nargs='+')
    parser.add_argument('-o', '--output', type=Path, required=True)
    args = parser.parse_args()
    rows = []; names = set()
    try:
        for path in args.outfits:
            if path.stat().st_size > 1024 * 1024:
                raise ValueError(f'{path}: outfit exceeds 1 MiB')
            name, row = convert(json.loads(path.read_text(encoding='utf-8-sig')), path.stem)
            key = name.translate(str.maketrans('ABCDEFGHIJKLMNOPQRSTUVWXYZ', 'abcdefghijklmnopqrstuvwxyz'))
            if key in names or len(rows) >= 1024:
                raise ValueError('duplicate profile or too many profiles')
            names.add(key); rows.append(row)
        data = 'AURORA_PRESET VI_METAPED 1\n' + '\n'.join(rows) + '\n'
        if len(data.encode('utf-8')) > 4 * 1024 * 1024:
            raise ValueError('output exceeds library size limit')
        with args.output.open('x', encoding='utf-8', newline='\n') as out:
            out.write(data)
    except (ValueError, TypeError, KeyError, OSError, OverflowError) as exc:
        parser.exit(1, f'Import failed: {exc}\n')
    print(f'Converted {len(rows)} outfit(s) to {args.output}')


if __name__ == '__main__':
    main()
