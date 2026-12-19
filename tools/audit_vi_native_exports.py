"""Offline aggregate consistency audit; never imports or executes bindings."""
import argparse, collections, json, re, zipfile
from pathlib import Path

def audit(archive, folder):
    folder = Path(folder)
    ts = (folder / "rage9_natives.d.ts").read_text(encoding="utf-8-sig")
    cpp = (folder / "rage9_natives.hpp").read_text(encoding="utf-8-sig")
    lua = (folder / "rage9_natives.lua").read_text(encoding="utf-8-sig")
    rows = re.findall(r'/\*\* (0x[0-9A-Fa-f]+) \| VA 0x[0-9A-Fa-f]+ \| (V\d)([^\n]*?)\*/\s*export function (\w+)\(([^\n]*?)\): ([^;]+);', ts)
    sets = {"typescript": [r[0].upper() for r in rows], "cpp": [x.upper() for x in re.findall(r'\b(?:Invoke<[^>]+>|InvokeVoid)\((0x[0-9A-Fa-f]+)ULL', cpp)], "lua": [x.upper() for x in re.findall(r'^function \w+\([^\n]*?InvokeNative\("(0x[0-9A-Fa-f]+)"', lua, re.M)]}
    if not rows or any(len(v) != len(set(v)) for v in sets.values()):
        raise ValueError("Empty or duplicate export entries")
    if any(set(v) != set(sets["typescript"]) for v in sets.values()):
        raise ValueError("Exports disagree on identifier coverage")
    with zipfile.ZipFile(archive) as z:
        names = [n for n in z.namelist() if n.endswith('/native_dictionary_data.inc')]
        if len(names) != 1: raise ValueError("Expected one dictionary source")
        data = z.read(names[0]).decode('utf-8').split('constexpr NativeEntry vi_entries[] = {', 1)[1]
    old = re.findall(r'^\s*\{"([^"]*)", "([^"]*)", "(0x[0-9A-Fa-f]+)"', data, re.M)
    names = {r[2].upper(): r[1] for r in old}
    if not old or len(names) != len(old): raise ValueError("Empty or duplicate VI dictionary entries")
    return {"reference": "external native-name reference GTA VI build 1.0.2.1; user supplied exports", "dictionary_entries": len(old), "exports": {k: len(v) for k,v in sets.items()}, "identical_identifier_coverage": True, "matching_entries": sum(r[0].upper() in names for r in rows), "different_name_strings": sum(r[0].upper() in names and r[3] != names[r[0].upper()] for r in rows), "namespace_count": len(re.findall(r'^export namespace ', ts, re.M)), "source_verification_levels": dict(sorted(collections.Counter(r[1] for r in rows).items())), "type_mentions_by_function": {t: sum(bool(re.search(r'\b'+t+r'\b', r[4]+' '+r[5])) for r in rows) for t in ['NativePtr','FloatOutPtr','ScrGuid128Ref','YmmBlock256']}, "runtime_validated": False}

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('exports', type=Path)
    args=parser.parse_args()
    print(json.dumps(audit(args.archive, args.exports), indent=2))
