from pathlib import Path
import csv, os, runpy, tempfile
root=Path(__file__).resolve().parents[1]
evidence=root/'success-story/evidence'
def check(condition,label):
    if not condition:
        raise ValueError(label)
def rows(path):
    with path.open() as f:
        return list(csv.DictReader(f))
def main():
    report=bytes.fromhex((root/'logs/report-607.hex').read_text())
    check(len(report)==1024 and report[24:]==bytes([225])*1000,'report details')
    initial=Path.cwd()
    try:
        with tempfile.TemporaryDirectory() as work:
            os.chdir(work)
            runpy.run_path(str(root/'firmware/sweep/plan.py'))
            runpy.run_path(str(root/'firmware/sweep/decode.py'))['decode'](report)
            check(rows(Path('results.csv'))==rows(evidence/'sweep.csv'),'sweep replay')
    finally:
        os.chdir(initial)
    ledger=(evidence/'writer.txt').read_text().splitlines()
    check(len(ledger)==449 and 'state=7 terminal=5445524D issued=448 completed=448 verified=448' in ledger[0],'writer completion')
    for i,line in enumerate(ledger[1:]):
        check(line.startswith(f'{i:03X} ') and line.endswith(f'wait=0 program={0x6800|i:04X}0000 read={0xee00|i:04X}0000 verified=1'),f'page {i}')
    tests=rows(evidence/'retention.csv')
    check(len(tests)==len({r['expected_sha256'] for r in tests})==5,'distinct patterns')
    end=0
    for r in tests:
        start=int(r['offset_bytes'])
        check(start>=end and start%1048576==0 and int(r['length_bytes'])==1048576,'alignment')
        end=start+1048576
        check(end<=512110190592 and len(bytes.fromhex(r['expected_sha256']))==32 and r['expected_sha256']==r['after_flush_sha256']==r['after_psu_off_sha256'],'retention')
    print('Verified 1000 decoded trials, 448 page records and 5 retention hash triples')
if __name__=='__main__':
    main()
