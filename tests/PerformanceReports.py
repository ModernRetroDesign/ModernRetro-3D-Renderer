# SPDX-License-Identifier: MIT
"""Matched benchmark identity, missing evidence and regression gates."""
import importlib.util,pathlib,unittest,copy
p=pathlib.Path(__file__).resolve().parents[1]/'tools/benchmark_performance.py'
s=importlib.util.spec_from_file_location('benchmark',p);m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
class Comparison(unittest.TestCase):
 def test_identity_and_missing_samples(self):
  base={k:1 for k in ('build','device','validation','layerEnvironment','cpu','platform','objects','frames','resolution','hardware','host')}
  stages={k:{'count':32,'median':1} for k in ('update','renderCall','prepare','record','GPU','shadow')}
  base['workloads']={'fixture':stages|{'pixelDigest':7}}
  self.assertEqual(m.compare(base,base)['regressions'],0)
  changed=copy.deepcopy(base);changed['hardware']=2;self.assertEqual(m.compare(base,changed)['status'],'incomparable')
  changed=copy.deepcopy(base);del changed['device'];self.assertEqual(m.compare(base,changed)['status'],'incomparable')
  changed=copy.deepcopy(base);changed['workloads']['fixture']['GPU']['count']=0
  self.assertEqual(len(m.compare(base,changed)['measurements']),5)
  changed=copy.deepcopy(base);changed['workloads']['fixture']['renderCall']['median']=2
  self.assertEqual(m.compare(base,changed)['regressions'],1)
  changed['workloads']['fixture']['pixelDigest']=8;self.assertFalse(m.compare(base,changed)['pixelDigestsEqual'])
  changed=copy.deepcopy(base);base['workloads']['fixture']['shadow']['median']=0;changed['workloads']['fixture']['shadow']['median']=0
  self.assertIsNone(m.compare(base,changed)['measurements'][-1]['changePercent'])
  with self.assertRaises(ValueError):m.compare(base,changed,relative=-1)
  changed=copy.deepcopy(base);base['memoryAfter']={'privateCommit':100};changed['memoryAfter']={'privateCommit':201}
  self.assertEqual(m.compare(base,changed,memory_relative=0,memory_absolute=100)['regressions'],1)
if __name__=='__main__':unittest.main()
