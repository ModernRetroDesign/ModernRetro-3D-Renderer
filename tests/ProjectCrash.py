# SPDX-License-Identifier: MIT
"""Kill real writer subprocesses at durable publication boundaries; own data only."""
import argparse,hashlib,json,pathlib,subprocess,tempfile,time,unittest
p=argparse.ArgumentParser();p.add_argument('--child',required=True);args,remaining=p.parse_known_args()
def write(path,data):path.write_text(json.dumps(data,separators=(',',':'),sort_keys=True))
def document():return dict(schema=1,id='crash-project',name='Saved original',creator='Original test',revision='1.0.0',target=dict(system='nes-ntsc',backend='ares',backendVersion='v148',backendCommit='0aafd85789215e84e1e43415c07d4c88461b7899',sha256=['a'*64]),modes=[],files={},components=[],authoring={})
def seed(root):
    root.mkdir();(root/'revisions').mkdir();d=document();data=json.dumps(d,separators=(',',':'),sort_keys=True).encode();h=hashlib.sha256(data).hexdigest();(root/'revisions'/f'{h}.json').write_bytes(data);write(root/'head.json',dict(schema=1,revision=h,previous=''));return h
def revision(root):
    h=json.loads((root/'head.json').read_text())['revision'];data=(root/'revisions'/f'{h}.json').read_bytes();assert hashlib.sha256(data).hexdigest()==h;return json.loads(data)
class Crash(unittest.TestCase):
    def terminate(self,root,mode,phase):
        ready=root.parent/(mode+'-'+phase+'.ready');proc=subprocess.Popen([args.child,str(root),mode,phase,str(ready)],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        deadline=time.monotonic()+15
        while not ready.exists() and proc.poll() is None and time.monotonic()<deadline:time.sleep(.01)
        if not ready.exists():
            proc.kill();out,err=proc.communicate();self.fail(f'Boundary not reached: {mode}/{phase}: {out!r} {err!r}')
        proc.kill();proc.communicate(timeout=10);self.assertNotEqual(proc.returncode,0)
    def test_project_process_death(self):
        for mode,phase,new in [('asset','asset-staged',False),('asset','asset-published',False),('save','revision-published',False),('save','before-head',False),('save','after-head',True),('autosave','before-autosave-head',False),('autosave','after-autosave-head',False)]:
            with self.subTest(mode=mode,phase=phase),tempfile.TemporaryDirectory(prefix='mrr-crash-project-') as td:
                root=pathlib.Path(td)/'project';old=seed(root);self.terminate(root,mode,phase)
                self.assertEqual(revision(root)['name'],'Terminated working revision' if new else 'Saved original')
                self.assertTrue((root/'revisions'/f'{old}.json').is_file())
                if phase=='after-autosave-head':
                    autos=json.loads((root/'autosaves.json').read_text());self.assertEqual(len(autos),1);self.assertEqual(hashlib.sha256((root/'revisions'/f'{autos[0]}.json').read_bytes()).hexdigest(),autos[0])
                self.assertTrue(json.loads((root/'session.json').read_text())['active'])
    def test_registry_process_death(self):
        for mode,phase in [('install','install-assets-staged'),('install','registry-staged'),('install','before-registry-head'),('install','after-registry-head'),('upgrade','upgrade-assets-staged'),('upgrade','before-registry-head'),('upgrade','after-registry-head'),('uninstall','uninstall-preflight'),('uninstall','after-registry-head'),('activation','activation-view-ready'),('activation','activation-published')]+[('transaction',p) for p in ['transaction-prepared','before-transaction-head','transaction-registry-staged','after-transaction-head','transaction-active','transaction-cleanup-complete']]:
            with self.subTest(mode=mode,phase=phase),tempfile.TemporaryDirectory(prefix='mrr-crash-registry-') as td:
                base=pathlib.Path(td);root=base/'registry';root.mkdir();package=dict(format='mrr-complete-remaster',version=1,project=document(),requiresPackages=[],conflicts=[],limitations='')
                for name,version in [('package','1.0.0'),('update','1.1.0')]:
                    dest=base/name;dest.mkdir();package['project']['revision']=version;write(dest/'package.json',package)
                if mode!='install':subprocess.run([args.child,str(root),'install','none',str(base/'unused')],check=True,capture_output=True)
                self.terminate(root,mode,phase)
                hp=root/'registry-head.json'
                if not hp.exists():self.assertEqual(mode,'install');continue
                head=json.loads(hp.read_text())['revision'];data=(root/'registry'/f'{head}.json').read_bytes();self.assertEqual(hashlib.sha256(data).hexdigest(),head);snapshot=json.loads(data)
                if mode=='install':self.assertEqual(len(snapshot['installed']),1)
                elif mode=='upgrade':self.assertEqual(snapshot['installed']['crash-project']['package']['project']['revision'],'1.1.0' if phase=='after-registry-head' else '1.0.0')
                elif mode=='uninstall':self.assertEqual(len(snapshot['installed']),0 if phase=='after-registry-head' else 1)
                else:
                    self.assertEqual(len(snapshot['installed']),1)
                    if mode=='transaction':self.assertEqual(snapshot['installed']['crash-project']['enabled'],phase in ['transaction-prepared','before-transaction-head','transaction-registry-staged'])
if __name__=='__main__':unittest.main(argv=['ProjectCrash.py',*remaining])
