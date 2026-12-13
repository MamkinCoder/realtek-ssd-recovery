from pathlib import Path
import struct,collections,csv
def decode(raw):
 run,n,code,phase,last,batch=struct.unpack_from('<6I',raw)
 print(run,n,hex(code),phase,hex(last),batch)
 assert run==607 and n<=1000
 order=Path('order.bin').read_bytes()
 rows=[]
 for i in range(n):
  d,f,a,b=order[4*i:4*i+4]
  x=raw[i+24]
  success=i==n-1 and code==0xd201 and last==0
  rows.append([f'B-03-{i+1:04}',i//100+1,'02 then 10' if d&128 else '10 then 02',d&127,f,a,b,int(not success),x])
 with open('results.csv','x') as out:
  w=csv.writer(out)
  w.writerow(['trial','batch','order_hex','drive','feature02','delay_between','delay_before_f9','status','detail'])
  w.writerows(rows)
 print(collections.Counter(tuple(r[-2:]) for r in rows))
 if code==0xd201:
  assert rows[-1][-2:]==[0,0]
  print('candidate',rows[-1])
 elif code==0xff02:assert n==batch==1000
 else:raise ValueError('incomplete')
