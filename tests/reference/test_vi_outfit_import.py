import importlib.util
from pathlib import Path
import tempfile
import unittest
import subprocess
import sys
import json

SCRIPT = Path(__file__).resolve().parents[2] / 'tools' / 'import_vi_outfits.py'
spec = importlib.util.spec_from_file_location('vi_import', SCRIPT)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

class OutfitImport(unittest.TestCase):
    def test_full_width(self):
        _, row = module.convert({'name':'Test', 'model_hash64':'0xfedcba9876543210', 'appearance_donor_hash64':'0x8000000000000001', 'items':[{'item':'0xffffffff','var':'0x0'}], 'granular_morphs':[{'expr':'0x02','val':-1.25}]}, 'unused')
        self.assertIn('18364758544493064720 9223372036854775809', row)
        self.assertTrue(row.endswith('1 4294967295 0 1 2 -1.25'))
    def test_invalid(self):
        for obj in [{'model_hash64':-1}, {'model_hash64':2**64}, {'items':[], 'player_scale':float('nan')}, {'items':[{'item':1,'var':2}]*2}, {'items':[], 'body_height_cm':300}, {'outfit_handle':1,'base_outfit_hash':2}, {'unrelated':1}]:
            with self.assertRaises(ValueError): module.convert(obj,'Test')
    def test_no_overwrite(self):
        with tempfile.TemporaryDirectory() as d:
            inp=Path(d)/'x.json';out=Path(d)/'out.cfg';inp.write_text(json.dumps({'outfit_handle':'0x123'}))
            args=[sys.executable,str(SCRIPT),str(inp),'-o',str(out)]
            self.assertEqual(subprocess.run(args,capture_output=True).returncode,0)
            before=out.read_bytes()
            self.assertNotEqual(subprocess.run(args,capture_output=True).returncode,0)
            self.assertEqual(out.read_bytes(),before)

if __name__=='__main__': unittest.main()
