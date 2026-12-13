"""Compare reference metadata only, without generating any native execution code.
Usage: python compare_references.py natives.h native_dictionary_data.inc output_dir
"""
import collections, csv, json, re, sys
from pathlib import Path

def from_header(path):
    ns=None; rows=collections.defaultdict(list)
    for line in path.read_text().splitlines():
        if m:=re.match(r'\s*namespace (\w+)',line): ns=m[1]
        if not re.match(r'\s*static ',line): continue
        m=re.match(r'\s*static\s+(.+?)\s+(\w+)\s*\((.*?)\)\s*\{',line)
        if not m: raise ValueError(line)
        ret,name,args=m.groups(); params=[]
        if args.strip() not in ('','void'):
            for arg in args.split(','):
                typ, pname=re.fullmatch(r'(.+?)[\s]*(\b\w+)',arg.strip()).groups()
                params.append(typ.strip())
        rows[f'{ns}::{name}'].append((ret,tuple(params)))
    return rows

def from_inc(path):
    editions={}; edition=None
    for line in path.read_text().splitlines():
        if m:=re.match(r'constexpr NativeEntry (\w+)_entries\[\]',line):
            edition=m[1]; editions[edition]=collections.defaultdict(list)
        elif line.startswith('    {'):
            ns,name,_hash,ret,params,_wrapper=json.loads('['+line.strip()[1:-2].replace('nullptr','null')+']')
            editions[edition][f'{ns}::{name}'].append((ret,tuple(p.split('\t',1)[0] for p in params.splitlines())))
    return editions

def shape(sig):

    return tuple(re.sub(r'\s+','',t) for t in (sig[0],*sig[1]))

def display(rows):
    return ' | '.join(f'{r} ({", ".join(p)})' for r,p in rows)

def main():
    header,inc,out=map(Path,sys.argv[1:]); out.mkdir(parents=True,exist_ok=True)
    old=from_header(header); editions=from_inc(inc)
    assert set(editions)=={'legacy','enhanced','vi'}
    allkeys=set(old).union(*(set(x) for x in editions.values()))
    both=set.intersection(*(set(x) for x in editions.values()))
    strict={k for k in both if all(len(x[k])==1 for x in editions.values()) and len({shape(x[k][0]) for x in editions.values()})==1}
    summary={'sdk_2016_wrappers':sum(map(len,old.values())), 'sdk_2016_namespaces':len({k.split('::')[0] for k in old}), 'three_edition_exact_name_overlap':len(both),'three_edition_unique_type_shape_overlap':len(strict),'editions':{}}
    for name,rows in editions.items():
        shared=set(old)&set(rows)
        matched={k for k in shared if len(old[k])==len(rows[k])==1 and shape(old[k][0])==shape(rows[k][0])}
        summary['editions'][name]={'entries':sum(map(len,rows.values())),'unique_names':len(rows),'name_overlap_with_2016':len(shared),'unique_type_shape_match_with_2016':len(matched)}
    with (out/'signature_comparison.csv').open('w',newline='',encoding='utf-8-sig') as f:
        w=csv.writer(f);w.writerow(['qualified_name','sdk_2016_signature','legacy_signature','enhanced_signature','vi_signature','three_edition_status'])
        for k in sorted(allkeys):
            status='same_reference_type_shape' if k in strict else 'different_or_ambiguous_reference_types' if k in both else 'not_listed_in_all_three'
            w.writerow([k,display(old.get(k,[])),*(display(editions[e].get(k,[])) for e in ('legacy','enhanced','vi')),status])
    (out/'comparison_summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary,indent=2))
if __name__=='__main__': main()
