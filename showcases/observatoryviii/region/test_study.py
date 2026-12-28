import copy
import unittest
from study import *

class RegionalTests(unittest.TestCase):
    def test_fifo_by_reception_time(self):
        rows=offers(101)
        first=run(rows,False,True)[0]
        self.assertEqual(first,run(list(reversed(rows)),False,True)[0])
        self.assertEqual(first[0,0,60][2],0)
        self.assertGreater(first[0,0,0][2],first[0,0,60][2])

    def test_inventory_and_paired_ablation(self):
        rows=offers(101)
        self.assertEqual(len(rows),32768)
        self.assertEqual(len({(d,c,s) for d,c,s,e,slot in rows}),32768)
        self.assertEqual(rows,offers(101)); self.assertNotEqual(rows,offers(202))
        results={}
        for name,(cross,shared) in CASES.items():
            r,contacts,counts=run(rows,cross,shared)
            self.assertTrue(validate(rows,r,contacts,counts,shared))
            results[name]=r
            summary=summarize(rows,r)
            self.assertEqual(sum(summary['outcomes'].values()),32768)
            self.assertEqual(sum(d['offered'] for d in summary['districts']),32768)
        self.assertTrue(any(v[0]=='cross_collision' for v in results['interference'].values()))
        self.assertFalse(any(v[0]=='cross_collision' for v in results['isolated'].values()))
        self.assertNotEqual(sum(v[0]=='delivered' for v in results['shared'].values()),sum(v[0]=='delivered' for v in results['isolated'].values()))
        self.assertTrue(any(v[0] in ('queue_drop','queued_end') for v in results['shared'].values()))
        # Shared capacity cannot change the prior local/cross collision decisions.
        for k in results['isolated']:
            self.assertEqual(results['isolated'][k][0]=='local_collision',results['shared'][k][0]=='local_collision')
            self.assertEqual(results['interference'][k][0] in ('local_collision','cross_collision'),results['linked'][k][0] in ('local_collision','cross_collision'))

    def test_reject_identity_and_contact_tampering(self):
        rows=offers(101); r,contacts,counts=run(rows,False,True)
        with self.assertRaises(ValueError): validate(rows+[rows[0]],r,contacts,counts,True)
        corrupt=dict(r); del corrupt[next(iter(corrupt))]
        with self.assertRaises(ValueError): validate(rows,corrupt,contacts,counts,True)
        delivered=next(k for k,v in r.items() if v[0]=='delivered')
        corrupt=copy.deepcopy(r); corrupt[delivered][2]=100
        with self.assertRaises(ValueError): validate(rows,corrupt,contacts,counts,True)
        with self.assertRaises(ValueError): validate(rows,r,[],counts,True)
        bad=dict(counts); bad[next(iter(bad))]+=1
        with self.assertRaises(ValueError): validate(rows,r,contacts,bad,True)

    def test_small_collision_and_outage(self):
        # Distinct districts, same collector and slot, collide only when linked.
        rows=[(0,0,0,0,1),(1,0,0,0,1),(4,0,1,1,3)]
        isolated,ci,ni=run(rows,False,False); linked,cl,nl=run(rows,True,True)
        self.assertEqual(isolated[0,0,0][0],'delivered')
        self.assertEqual(linked[0,0,0][0],'cross_collision')
        self.assertIn((1,4,0,1,'satellite'),cl)
        self.assertTrue(validate(rows,linked,cl,nl,True,full=False))

if __name__=='__main__': unittest.main()
