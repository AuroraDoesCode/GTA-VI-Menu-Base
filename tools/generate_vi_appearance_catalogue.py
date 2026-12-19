#!/usr/bin/env python3
"""Generate immutable appearance reference rows from the supplied schema-6 catalogue."""
import argparse, json, math, re
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'docs/reference/gta_vi/names.json'
OUTPUT = ROOT / 'src/games/gta_vi/catalogues/appearance_reference_data.inc'

def key(value, bits):
    if not isinstance(value, str) or not re.fullmatch(r'0[xX][0-9a-fA-F]+', value):
        raise ValueError('invalid hexadecimal key')
    n = int(value, 16)
    if not 0 < n < 1 << bits:
        raise ValueError('key outside expected width')
    return n

def string(value):
    if not isinstance(value, str) or '\0' in value or '\n' in value or '\r' in value:
        raise ValueError('invalid catalogue text')
    return json.dumps(value, ensure_ascii=False)

def rows(data):
    if data.get('schema_version') != 6:
        raise ValueError('expected schema 6')
    for h, p in data['peds'].items():
        yield ('Model', key(h, 64), 0, 0, p['name'], p['category'], p['model'], '', 0., 0.)
    for h, p in data['outfits'].items():
        yield ('Outfit', key(h, 32), 0, 0, p['name'], 'Base outfit', '', p['gender'], 0., 0.)
    for field, kind in [('wardrobe_items', 'Clothing'), ('tattoos', 'Tattoo')]:
        for p in data[field]:
            yield (kind, key(p['item_hash'], 32), key(p['cat_hash'], 32), key(p['var_hash'], 32) if p.get('var_hash') else 0, p['name'], p['slot'], p.get('zone', 'Grooming' if p.get('grooming') else ''), p['gender'], 0., 0.)
    for p in data['body_morphs']:
        lo, hi = p['min'], p['max']
        if not (math.isfinite(lo) and math.isfinite(hi) and -2 <= lo <= hi <= 2.5):
            raise ValueError('invalid profile morph range')
        yield ('Morph', key(p['expr_hash'], 32), 0, 0, p['name'], p['region'], '', '', lo, hi)

def render(data):
    records = sorted(rows(data), key=lambda r: (r[0], r[4].casefold(), r[1], r[3]))

    ids = [(r[0], r[1], r[3]) for r in records]
    if len(set(ids)) != len(ids):
        raise ValueError('duplicate record identity')
    return '// Generated from user-supplied names.json; do not edit.\n' + ''.join(
        f'{{Kind::{k},0x{h:016X}ULL,0x{cat:08X}U,0x{var:08X}U,{string(name)},{string(group)},{string(detail)},{string(gender)},{float(lo):.6f}f,{float(hi):.6f}f}},\n'
        for k,h,cat,var,name,group,detail,gender,lo,hi in records)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    text = render(json.loads(SOURCE.read_text(encoding='utf-8')))
    if args.check:
        if OUTPUT.read_text(encoding='utf-8') != text:
            raise SystemExit('generated catalogue differs')
    else:
        OUTPUT.write_text(text, encoding='utf-8', newline='\n')
if __name__ == '__main__':
    main()
