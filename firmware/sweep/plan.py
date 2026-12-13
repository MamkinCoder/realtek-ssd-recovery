from pathlib import Path
import csv
with (Path(__file__).resolve().parents[2]/'logs/combined.csv').open() as f:
 rows=[r for r in csv.DictReader(f) if r['trial'].startswith('B-03-')]
if len(rows)!=1000:raise ValueError('incomplete order')
order=bytes(v for r in rows for v in (int(r['drive'])|(128 if r['order_hex']=='02 then 10' else 0),int(r['feature02']),int(r['delay_between']),int(r['delay_before_f9'])))
Path('order.bin').write_bytes(order)
