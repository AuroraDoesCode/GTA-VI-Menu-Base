"""Offline GTA VI reference audit and searchable local catalogue (Python stdlib only).
No game connection, runtime code, address/RVA export, or automatic dictionary updates.
"""
import argparse
import collections
from contextlib import closing
import hashlib
import json
from pathlib import Path
import re
import sqlite3
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
INC = ROOT / 'src/games/gta_vi/natives/native_dictionary_data.inc'
DATASETS = ('ammo', 'animDicts', 'animalTunings', 'doorTunings', 'enums',
            'explosions', 'pedCapsules', 'pedNavCapabilities', 'peds', 'pickups',
            'vehicleColors', 'vehiclePlates', 'vehicles', 'weaponAccuracies',
            'weaponDamageModifiers', 'weapons', 'DrawableList', 'FragmentList')


def sha256(path):
    with open(path, 'rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest() if hasattr(hashlib, 'file_digest') else hashlib.sha256(stream.read()).hexdigest()


def member(archive, filename):
    matches = [n for n in archive.namelist() if n.rsplit('/', 1)[-1] == filename]
    if len(matches) != 1:
        raise ValueError(f'Expected exactly one {filename}: found {len(matches)}')
    return archive.read(matches[0]).decode('utf-8-sig')


def hash64(value):
    if not isinstance(value, str) or not re.fullmatch(r'0[xX][0-9a-fA-F]{1,16}', value):
        raise ValueError(f'Invalid reference hash: {value!r}')
    return f'0x{int(value, 16):016X}'


def unique(rows):
    result = {}
    for row in rows:
        key = hash64(row['hash'])
        if key in result:
            raise ValueError(f'Duplicate reference hash: {key}')
        result[key] = row
    return result


def aurora_rows(path):
    rows = []
    active = False
    for line in path.read_text(encoding='utf-8').splitlines():
        if line.startswith('constexpr NativeEntry gta_vi_entries[]'):
            active = True
            continue
        if not active:
            continue
        if line.strip() == '};':
            break

        raw = line.strip()
        if not raw:
            continue
        if not raw.startswith('{') or not raw.endswith('},'):
            raise ValueError(f'Unexpected VI dictionary row: {raw[:80]}')
        body = raw[1:-2]
        body = re.sub(r',\s*nullptr$', ', null', body)
        ns, name, key, ret, params, wrapper = json.loads('[' + body + ']')
        rows.append(dict(hash=key, namespace=ns, name=name, return_type=ret,
                         params=[p.split('\t', 1)[0] for p in params.splitlines()], wrapper_of=wrapper))
    if not rows:
        raise ValueError('VI dictionary missing or empty')
    return unique(rows)


def reference_rows(path):
    with zipfile.ZipFile(path) as archive:
        data = json.loads(member(archive, 'natives-1794606036.json'))

    rows = [dict(hash=v['id'], namespace=v['namespace'], name=name,
                 return_type=v.get('ret'), params=v['params'], vm_cells=v['args'],
                 confidence=v.get('confidence', 'unspecified'))
            for name, v in data['natives'].items()]
    return unique(rows), data.get('build', {})


def named(name):
    return not bool(re.fullmatch(r'_?0x[0-9a-f]+', name, re.I))


def return_family(value):

    if value is None:
        return 'void'
    value = value.lower().replace(' ', '')
    return {'hash': 'uint', 'boolean': 'bool', 'vector3': 'vector3',
            'uint32_t': 'uint', 'unsignedint': 'uint'}.get(value, value)


def audit(ours, theirs):
    summary = collections.Counter(aurora=len(ours), reference=len(theirs),
                                  aurora_named=sum(named(r['name']) for r in ours.values()),
                                  reference_named=sum(named(r['name']) for r in theirs.values()))
    details = []
    for key in sorted(ours.keys() | theirs.keys()):
        a, b = ours.get(key), theirs.get(key)
        flags = []
        if a is None or b is None:
            flags.append('reference_only' if a is None else 'aurora_only')
        else:
            summary['shared'] += 1
            if a['name'] != b['name']:
                flags.append('name_difference')
                if named(a['name']) and not named(b['name']):
                    flags.append('aurora_name_only')
                elif named(b['name']) and not named(a['name']):
                    flags.append('reference_name_only')
                elif named(a['name']) and named(b['name']):
                    flags.append('named_conflict')
            if a['namespace'] != b['namespace']:
                flags.append('namespace_difference')
            if named(a['name']) and named(b['name']):
                summary['mutually_named'] += 1
                if len(a['params']) != len(b['params']):
                    flags.append('reference_parameter_count_difference')
                if len(b['params']) != b['vm_cells']:
                    summary['reference_vm_cells_differ_from_parameter_count'] += 1
                if [p.lower().replace(' ', '') for p in a['params']] != [p.lower().replace(' ', '') for p in b['params']]:
                    flags.append('reference_parameter_spelling_difference')
                if return_family(a['return_type']) != return_family(b['return_type']):
                    flags.append('reference_return_spelling_difference')
        summary.update(flags)
        details.append((key, a, b, flags))
    for field in ('shared', 'aurora_only', 'reference_only', 'name_difference', 'aurora_name_only',
                  'reference_name_only', 'named_conflict', 'namespace_difference', 'mutually_named',
                  'reference_parameter_count_difference', 'reference_parameter_spelling_difference',
                  'reference_vm_cells_differ_from_parameter_count', 'reference_return_spelling_difference'):
        summary.setdefault(field, 0)
    return dict(summary), details


def catalogue_rows(dataset, data):
    if dataset == 'enums':
        for name, values in data.items():
            yield name, '', 'enum', json.dumps(values, ensure_ascii=False, separators=(',', ':'))
        return
    for row in data:
        if isinstance(row, str):
            yield row, '', dataset, ''
            continue
        key = row.get('HexHash', '')
        if key and 'Hash' in row and int(key, 16) != row['Hash']:
            raise ValueError(f'{dataset}: inconsistent hash {key}')
        name = row.get('Name') or key or str(row.get('Index', ''))
        if not name:
            raise ValueError(f'{dataset}: missing reference label')
        category = row.get('VehicleClass') or row.get('WeaponType') or row.get('AgeGroup') or dataset
        yield name, key, category, json.dumps(row, ensure_ascii=False, separators=(',', ':'))


def build(db_path, reference_path, dump_path, inc=INC):
    ours = aurora_rows(inc)
    theirs, build_info = reference_rows(reference_path)
    summary, details = audit(ours, theirs)
    db_path = Path(db_path)
    db_path.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(dir=db_path.parent) as temp:
        staged = Path(temp) / 'index.sqlite'
        with closing(sqlite3.connect(staged)) as db:
            db.executescript('''CREATE TABLE metadata(key TEXT PRIMARY KEY, value TEXT NOT NULL);
                CREATE TABLE native_reference(hash TEXT PRIMARY KEY, aurora TEXT, reference TEXT, flags TEXT NOT NULL);
                CREATE TABLE catalogue(dataset TEXT NOT NULL, name TEXT NOT NULL, hash TEXT NOT NULL,
                    category TEXT NOT NULL, detail TEXT NOT NULL);
                CREATE INDEX catalogue_name ON catalogue(dataset, name COLLATE NOCASE);
                CREATE INDEX catalogue_hash ON catalogue(dataset, hash COLLATE NOCASE);''')
            db.executemany('INSERT INTO native_reference VALUES (?,?,?,?)',
                           ((k, json.dumps(a) if a else None, json.dumps(b) if b else None, json.dumps(f))
                            for k, a, b, f in details))
            counts = {}
            with zipfile.ZipFile(dump_path) as archive:
                readme = member(archive, 'README.md')
                version = re.search(r'\b1\.0\.2\.1\b', readme)
                dump_build = version.group(0) + ' (source README)' if version else 'not established'
                for dataset in DATASETS:
                    is_ini = dataset.endswith('List')
                    content = member(archive, dataset + ('.ini' if is_ini else '.json'))
                    data = [s.strip() for s in content.splitlines() if s.strip()] if is_ini else json.loads(content)
                    db.executemany('INSERT INTO catalogue VALUES (?,?,?,?,?)',
                                   ((dataset, *r) for r in catalogue_rows(dataset, data)))
                    counts[dataset] = len(data)
            manifest = {'schema': 1, 'edition': 'GTA VI', 'dump_build': dump_build,
                        'reference_build': build_info, 'aurora_sha256': sha256(inc),
                        'reference_sha256': sha256(reference_path), 'dump_sha256': sha256(dump_path),
                        'audit': summary, 'catalogues': counts,
                        'confidence': dict(collections.Counter(r['confidence'] for r in theirs.values())),
                        'scope': 'Offline reference metadata; no live support or ABI guarantee.'}
            db.executemany('INSERT INTO metadata VALUES (?,?)', ((k, json.dumps(v)) for k, v in manifest.items()))
            db.commit()
        staged.replace(db_path)
    return manifest


def query(db_path, dataset, term='', category='', limit=50, offset=0):
    if dataset not in DATASETS or not 1 <= limit <= 200 or offset < 0:
        raise ValueError('Invalid dataset, page size or offset')
    with closing(sqlite3.connect(Path(db_path).resolve().as_uri() + '?mode=ro', uri=True)) as db:
        db.row_factory = sqlite3.Row
        rows = db.execute('''SELECT name,hash,category FROM catalogue WHERE dataset=?
            AND (?='' OR instr(lower(name),lower(?))>0 OR instr(lower(hash),lower(?))>0)
            AND (?='' OR category=? COLLATE NOCASE)
            ORDER BY name COLLATE NOCASE, hash, rowid LIMIT ? OFFSET ?''',
            (dataset, term, term, term, category, category, limit, offset))
        return [dict(r) for r in rows]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    commands = p.add_subparsers(dest='command', required=True)
    b = commands.add_parser('build'); b.add_argument('reference', type=Path); b.add_argument('dumps', type=Path); b.add_argument('db', type=Path)
    q = commands.add_parser('search'); q.add_argument('db', type=Path); q.add_argument('dataset', choices=DATASETS); q.add_argument('term', nargs='?', default=''); q.add_argument('--category', default=''); q.add_argument('--limit', type=int, default=50); q.add_argument('--offset', type=int, default=0)
    n = commands.add_parser('native'); n.add_argument('db', type=Path); n.add_argument('hash', type=hash64)
    args = p.parse_args()
    if args.command == 'build': result = build(args.db, args.reference, args.dumps)
    elif args.command == 'search': result = query(args.db, args.dataset, args.term, args.category, args.limit, args.offset)
    else:
        with closing(sqlite3.connect(args.db.resolve().as_uri() + '?mode=ro', uri=True)) as db:
            row = db.execute('SELECT aurora,reference,flags FROM native_reference WHERE hash=?', (args.hash,)).fetchone()
            result = dict(zip(('aurora','reference','flags'), (json.loads(v) if v is not None else None for v in row))) if row else None
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == '__main__':
    main()
