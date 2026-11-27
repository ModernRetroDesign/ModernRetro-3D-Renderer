#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Run explicitly listed local-only cases. Never scans or exports game media/saves."""
import argparse
import json
from pathlib import Path
import subprocess
import time

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe',type=Path,required=True)
    parser.add_argument('--cases',type=Path,required=True)
    parser.add_argument('--out',type=Path,required=True)
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    records=[]
    for case in json.loads(args.cases.read_text()):
        source=Path(case)
        report=args.out/(source.stem+'-report.private.json')
        log=args.out/(source.stem+'.log')
        if report.exists() or log.exists():
            raise ValueError('Use a new output directory; preserve prior evidence')
        start=time.perf_counter()
        with log.open('w',encoding='utf-8') as output:
            result=subprocess.run([str(args.probe.resolve()),str(source),str(report)],stdout=output,stderr=subprocess.STDOUT)
        records.append({'case':str(source),'report':str(report),'exit':result.returncode,'elapsedSeconds':time.perf_counter()-start})
        print(source.name, 'PASS' if result.returncode==0 else 'FAILED',flush=True)
    (args.out/'campaign.private.json').write_text(json.dumps(records,indent=2)+'\n')
    raise SystemExit(any(item['exit'] for item in records))
