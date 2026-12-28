import json
import tempfile
import unittest
from pathlib import Path
from ingestion import screen
from calibrate import digest, gate

class IngestionTests(unittest.TestCase):
    def test_synthetic_medium_gates(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d); m,i,o=(p/x for x in ('m.json','i.json','o.json'))
            rows,outcomes=gate.fixture(); rows=[dict(row,profile='64-bit-mean-snir') for row in rows]
            def save(path,obj): path.write_text(json.dumps(obj,sort_keys=True))
            save(i,rows); save(o,outcomes)
            manifest={k:'synthetic only' for k in ('source','rights','acquisition_groups','decoder','eligibility_method','statistic_method')}
            manifest.update(collection=gate.COLLECTION,profile='64-bit-mean-snir',inventory_sha256=digest(i),outcomes_sha256=digest(o)); save(m,manifest)
            controls={'acoustic':{'depth_m':60,'sound_speed_m_s':1500},'optical':{'extinction_per_m':.1,'alignment_cos':1},'magnetic':{'alignment_cos':1}}
            for medium,context in controls.items():
                self.assertTrue(screen(medium,context,m,i,o)['result']['interval_within_tolerance'])
                with self.assertRaises(ValueError): screen(medium,{},m,i,o)
            with self.assertRaises(ValueError): screen('magnetic',{'alignment_cos':1.1},m,i,o)
            save(o,outcomes[:-1])
            with self.assertRaises(ValueError): screen('optical',controls['optical'],m,i,o)
