#!/usr/bin/env python3
"""Offline integrity audit of the archived Legacy reference. No game access."""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / 'src/games/gta_v_legacy/natives/reference/crossmap.original.txt'
EXPECTED_COUNT = 6593
EXPECTED_SHA256 = '2750af12cc441ca45f1588e24a5ea8524de79af7cfac6f87f62577bfefa3d471'


def inspect(raw: bytes, expected_count: int, expected_digest: str | None = None) -> dict:
    digest = hashlib.sha256(raw).hexdigest()
    source = raw.decode('utf-8-sig')
    match = re.search(r'std::array\s*<[^,>]+,\s*(\d+)\s*>\s+g_crossmap\s*=\s*\{([^{}]*)\}\s*;', source, re.S)
    if not match:
        raise ValueError('Missing or malformed reference declaration')
    declared = int(match.group(1))
    items = match.group(2).strip().removesuffix(',').split(',')
    if any(not re.fullmatch(r'0[xX][0-9a-fA-F]{1,16}', item.strip()) for item in items):
        raise ValueError('Invalid unsigned 64-bit hexadecimal entry')
    values = [int(item, 16) for item in items]
    unique = len(set(values))
    zeros = values.count(0)
    issues = []
    if declared != len(values): issues.append('declared count differs from actual count')
    if len(values) != expected_count: issues.append('unexpected reference count')
    if unique != len(values): issues.append('duplicate entries')
    if zeros: issues.append('zero entries')
    if expected_digest is not None and digest != expected_digest: issues.append('reference bytes changed')
    return {'declared': declared, 'actual': len(values), 'unique': unique,
            'duplicates': len(values)-unique, 'zeros': zeros, 'sha256': digest,
            'issues': issues, 'passed': not issues}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--json', action='store_true', help='Print machine-readable report')
    args = parser.parse_args()
    try:
        report = inspect(REFERENCE.read_bytes(), EXPECTED_COUNT, EXPECTED_SHA256)
    except (OSError, ValueError) as exc:
        report = {'passed': False, 'issues': [str(exc)]}
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        for key, value in report.items():
            print(f'{key}: {value}')
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
