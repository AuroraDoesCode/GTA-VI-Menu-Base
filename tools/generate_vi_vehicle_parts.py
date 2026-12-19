#!/usr/bin/env python3
"""Generate the neutral named vehicle-part reference list from archived source data."""
import argparse
import json
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'docs/reference/gta_vi/names.json'
OUTPUT = ROOT / 'assets/catalogues/vehicle_parts.txt'

def render():
    rows = json.loads(SOURCE.read_text(encoding='utf-8'))['vehicle_mod_items']
    result = []
    for key, name in sorted(rows.items(), key=lambda r: (r[1].casefold(), int(r[0],16))):
        number = int(key,16)
        assert 0 < number <= 0xffffffff and name and '\n' not in name and '\r' not in name and ' | ' not in name
        result.append(f'Named part | {name} | 0x{number:08x}\n')
    return ''.join(result).encode('utf-8')

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    data = render()
    if args.check:
        if not OUTPUT.exists() or OUTPUT.read_bytes() != data:
            raise SystemExit('Vehicle part catalogue is stale')
    else:
        OUTPUT.write_bytes(data)
