"""Generate metadata only from supplied reference archives, not native implementation code.
Usage: python tools/generate_native_dictionary.py LEGACY.zip ENHANCED.zip VI.zip
"""
import json, re, sys, zipfile
from pathlib import Path

def read(path,suffix):
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            matches=[n for n in z.namelist() if n.endswith(suffix)]
            assert len(matches)==1, (suffix,matches)
            return z.read(matches[0]).decode('utf-8-sig')
    return Path(path).read_text(encoding='utf-8-sig')

def legacy(path):
    ns=''; result=[]
    pattern=re.compile(r'^\s*NATIVE_DECL\s+(.+?)\s+(\w+)\((.*?)\)\s*\{.*?\}\s*//\s*(0x[0-9A-Fa-f]+)\b')
    for line in read(path,'/Stand/natives.hpp').splitlines():
        if m:=re.match(r'^namespace (\w+)',line): ns=m[1]
        if not line.strip().startswith('NATIVE_DECL '): continue
        m=pattern.match(line); assert m, line
        ret,name,args,h=m.groups(); params=[]
        if args.strip() and args.strip()!='void':
            for arg in args.split(','):
                a=re.fullmatch(r'(.+?)[\s]*(\b\w+)',arg.strip()); assert a, arg
                typ,pname=a.groups(); assert typ.strip(), arg
                params.append({'type':typ.strip(),'name':pname})
        result.append((ns,name,h,ret,params,None))
    return result

def enhanced(path):
    d=json.loads(read(path,'/natives_gen9.json'))
    return [(ns,x['name'],h,x['return_type'],x['params'],None) for ns,group in d.items() for h,x in group.items()]

def vi(path):
    d=json.loads(read(path,'/natives.json'))
    groups=d.get('namespaces',d)
    result=[]
    for ns,group in groups.items():
        if isinstance(group,dict):
            for h,x in group.items():
                result.append((ns,x['name'],x.get('hash',h),x['return_type'],x['params'],x.get('wrapper_of')))
        else:
            for x in group:
                result.append((ns,x['name'],x.get('hash'),x['return_type'],x['params'],x.get('wrapper_of')))
    return result

def q(s): return json.dumps(s,ensure_ascii=True) if s is not None else 'nullptr'

def output(rows):
    for ns,name,h,ret,params,wrapper in sorted(rows,key=lambda r:(r[0],r[1],r[2] or '')):
        if h: h=f'0x{int(h,16):016X}'
        args=''.join(f"{p['type']}\t{p['name']}\n" for p in params)
        assert all('\t' not in p['type'] and '\n' not in p['type'] and '\t' not in p['name'] and '\n' not in p['name'] for p in params)
        yield '    {'+', '.join(map(q,(ns,name,h,ret,args,wrapper)))+'},\n'

if __name__=='__main__':
    target=Path(__file__).resolve().parents[1]/'src'/'games'/'gta_vi'/'natives'/'native_dictionary_data.inc'
    with target.open('w',encoding='utf-8',newline='\n') as f:
        f.write('// Shared metadata: these are independent edition-specific reference snapshots.\n// No cross-edition fallback or runtime verification is implied.\n')
        for name,parser,path in zip(('gta_v_legacy','gta_v_enhanced','gta_vi'),(legacy,enhanced,vi),sys.argv[1:],strict=True):
            rows=parser(path); print(name,len(rows)); f.write(f'constexpr NativeEntry {name}_entries[] = {{\n'); f.writelines(output(rows)); f.write('};\n')
