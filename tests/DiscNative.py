# SPDX-License-Identifier: MIT
"""Normal BIOS boot and actual original CD-content continuation, private firmware."""
import argparse,hashlib,json,os,subprocess,tempfile,time
from pathlib import Path
from contextlib import nullcontext
p=argparse.ArgumentParser()
for key in ('child','directory','report'):p.add_argument('--'+key,required=True)
p.add_argument('--firmware-config',default=os.environ.get('MRR_TEST_PS1_FIRMWARE_CONFIG',''))
p.add_argument('--work',type=Path)
p.add_argument('--capture',choices=('both','on','off'),default='both')
p.add_argument('--observe-continuation',action='store_true',help='Record presentation failure as PARTIAL; never certify it as a pass. Default strict qualification fails on that comparison.')
p.add_argument('--include-saved-card-continuation',action='store_true',help='After original save/restart, test another disc-one boot and both tray changes using that genuine game-generated card.')
a=p.parse_args()
if not a.firmware_config or not Path(a.firmware_config).is_file():
    print('MISSING_FIRMWARE: provide a private PS1 firmware configuration to execute the BIOS-booted disc fixture.')
    raise SystemExit(77)
if a.work:
    a.work.mkdir(parents=True,exist_ok=False)
cases=[]
Path(a.report).parent.mkdir(parents=True,exist_ok=True)
for capture in (('on','off') if a.capture=='both' else (a.capture,)):
    if a.work:
        root=a.work/capture;root.mkdir()
    else:
        root=Path(tempfile.mkdtemp(prefix='disc-native-evidence-',dir=Path(a.report).parent))
    # Retain owned media/cards and the process outcome at success and failure.
    with nullcontext(root):
        pair=[]
        for phase in (('write','read','continue') if a.include_saved_card_continuation else ('write','read')):
            command=[a.child,phase,str(root),a.directory,a.firmware_config,capture]
            if a.observe_continuation:command.append('--observe-continuation')
            result=subprocess.run(command,capture_output=True,text=True,timeout=240)
            # The pinned upstream CD decoder also prints its TOC diagnostics.
            # Retain that output, and parse only our one explicitly typed report.
            with (root/(phase+'.native.log')).open('x',encoding='utf-8') as log:
                log.write(result.stdout+'\nSTDERR\n'+result.stderr)
            with (root/(phase+'.exit.private.json')).open('x',encoding='utf-8') as log:
                json.dump(dict(returnCode=result.returncode,capture=capture,phase=phase),log)
            if result.returncode:raise RuntimeError(f'{capture}/{phase}: exit={result.returncode}; {result.stdout} {result.stderr}')
            rows=[]
            for line in result.stdout.splitlines():
                if line.startswith('{'):
                    value=json.loads(line)
                    if value.get('format')=='mrr-m26-native-disc-continuation':rows.append(value)
            assert len(rows)==1,'Expected one typed native observation report'
            pair.append(rows[0]);pair[-1]['nativeLogSha256']=hashlib.sha256((result.stdout+'\nSTDERR\n'+result.stderr).encode()).hexdigest()
        assert pair[0]['progress']==pair[1]['loadedAtBoot']==3
        assert pair[0]['gameSetSha256']==pair[1]['gameSetSha256']
        assert pair[0]['cardHashesRetained']==pair[1]['cardHashesRetained']
        assert pair[0]['discTwoReadAndReinsertPrevious'] and pair[0]['negativeSelectionVerified']
        assert pair[0]['shutdownWithTrayOpen'] and pair[1]['discNumber']==2
        if a.include_saved_card_continuation:
            assert pair[2]['loadedAtBoot']==3 and pair[2]['discTwoReadAndReinsertPrevious']
            assert pair[2]['cardHashesRetained']==pair[0]['cardHashesRetained']
        cases.append(dict(capture=capture,distinctProcesses=True,cases=pair))
report=dict(format='mrr-m26-disc-continuation',version=1,configurations=cases,
    qualification='PARTIAL' if any(row['qualificationStatus']=='PARTIAL' for case in cases for row in case['cases']) else 'IMPLEMENTED_AND_VERIFIED',
    strictVisualQualificationRequested=not a.observe_continuation,
    limits='Original two-disc Mode-2/Form-1 fixture, ordinary NTSC-U BIOS boot, software GPU, digital port one, two normal raw cards. PARTIAL preserves a failed visual comparison; no commercial multi-disc continuation or desktop-widget qualification is implied.')
destination=Path(a.report);destination.parent.mkdir(parents=True,exist_ok=True)
if destination.exists():destination=destination.with_name(destination.stem+'-'+str(time.time_ns())+destination.suffix)
with destination.open('x',encoding='utf-8') as f:f.write(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
