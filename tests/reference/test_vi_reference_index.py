import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import vi_reference_index as v

class ReferenceTests(unittest.TestCase):
    def test_hash_validation(self):
        self.assertEqual(v.hash64('0xa'), '0x000000000000000A')
        for bad in ('-1', '0x', '0x10000000000000000', 'abc'):
            with self.assertRaises(ValueError): v.hash64(bad)
        with self.assertRaises(ValueError): v.unique([{'hash':'0x1'}, {'hash':'0x01'}])

    def test_real_embedded_dictionary(self):
        rows = v.aurora_rows(v.INC)
        self.assertEqual(len(rows), 6829)
        self.assertEqual(sum(v.named(r['name']) for r in rows.values()), 2517)

    def test_audit_vm_cells_not_parameter_count(self):
        a = {'name':'TEST','namespace':'TEST','params':['int'],'return_type':'BOOL'}
        b = dict(a, return_type='bool', vm_cells=3, confidence='guide')
        s, _ = v.audit({'1':a}, {'1':b})
        self.assertEqual(s['reference_parameter_count_difference'],0)
        self.assertEqual(s['reference_vm_cells_differ_from_parameter_count'],1)
        self.assertEqual(s['reference_return_spelling_difference'],0)

    def test_preserve_names_and_conflicts(self):
        a = {'name':'TEST','namespace':'TEST','params':[],'return_type':'void'}
        b = dict(a, name='_0x1', vm_cells=0, confidence='unnamed')
        s, details = v.audit({'1':a}, {'1':b})
        self.assertEqual(s['aurora_name_only'],1)
        self.assertEqual(details[0][1]['name'],'TEST')
        self.assertEqual(v.audit({'1':a}, {'1':dict(b,name='OTHER')})[0]['named_conflict'],1)

    def test_index_search_and_failed_rebuild(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t); vice = p/'vice.zip'; dumps = p/'dump.zip'; db = p/'out.db'
            with zipfile.ZipFile(vice,'w') as z:
                z.writestr('natives-1794606036.json',json.dumps({'natives':{}}))
            with zipfile.ZipFile(dumps,'w') as z:
                z.writestr('README.md','Build 1.0.2.1')
                for name in v.DATASETS:
                    if name.endswith('List'): z.writestr(name+'.ini','model_a\nmodel_b\n')
                    else:
                        data = {'test':[]} if name=='enums' else [{'Name':'alpha','Hash':1,'HexHash':'0x1'},{'Name':None,'Hash':2,'HexHash':'0x2'}]
                        z.writestr(name+'.json',json.dumps(data))
            manifest = v.build(db,vice,dumps)
            self.assertEqual(manifest['catalogues']['vehicles'],2)
            self.assertEqual(v.query(db,'vehicles','ALPHA')[0]['name'],'alpha')
            self.assertEqual(v.query(db,'vehicles','0x2')[0]['name'],'0x2')
            self.assertEqual(len(v.query(db,'DrawableList',limit=1,offset=1)),1)
            self.assertEqual(v.query(db,'vehicles',"' OR 1=1 --"),[])
            before = v.sha256(db)
            with zipfile.ZipFile(dumps,'w') as z: z.writestr('README.md','bad dump')
            with self.assertRaises(ValueError): v.build(db,vice,dumps)
            self.assertEqual(before,v.sha256(db))

    def test_inconsistent_hash(self):
        with self.assertRaises(ValueError): list(v.catalogue_rows('vehicles',[{'Name':'test','Hash':2,'HexHash':'0x1'}]))

if __name__=='__main__': unittest.main()
