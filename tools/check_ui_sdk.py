"""Check public UI and utility function names in runtime, editor stubs and documentation."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
runtime = (ROOT / 'src/scripting/runtime.cpp').read_text(encoding='utf-8')
stubs = (ROOT / 'sdk/auroravi.lua').read_text(encoding='utf-8')
docs = (ROOT / 'docs/sdk/LUA_API.md').read_text(encoding='utf-8')
failed = False

bootstrap = re.search(r'constexpr auto helpers = R"lua\((.*?)\)lua";', runtime, re.S)
if not bootstrap:
    raise SystemExit('Missing embedded Lua helper bootstrap')
utility = (ROOT / "src/scripting/script_utility.hpp").read_text(encoding="utf-8")
for namespace in ('g_imgui', 'g_draw', 'logger', 'config', 'util', 'notifications', 'script', 'scheduler', 'events', 'g_plugins'):
    table = re.search(r'i\.table\("' + namespace + r'",\s*\{(.*?)\}\);', runtime, re.S)
    if not table:
        raise SystemExit(f'Missing runtime registration: {namespace}')
    actual = set(re.findall(r'\{"(\w+)"\s*,', table.group(1)))
    actual.update(re.findall(r'\bfunction\s+' + namespace + r'\.(\w+)\(', bootstrap.group(1) + utility))
    declared = set(re.findall(r'\bfunction\s+' + namespace + r'\.(\w+)\(', stubs))
    documented = set(re.findall(r'\|\s*`' + namespace + r'\.(\w+)\(', docs))
    print(f'{namespace}: {len(actual)} registered, {len(declared)} declared, {len(documented)} documented')
    for label, difference in [('missing declarations', actual - declared), ('extra declarations', declared - actual), ('missing docs', actual - documented), ('extra docs', documented - actual)]:
        if difference:
            print(f'  {label}: {", ".join(sorted(difference))}')
            failed = True
raise SystemExit(int(failed))
