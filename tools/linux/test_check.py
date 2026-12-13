from check import inspect
from pathlib import Path
from tempfile import TemporaryDirectory
def put(path,val):
 path.parent.mkdir(parents=True,exist_ok=True)
 path.write_text(val)
with TemporaryDirectory() as t:
 s=Path(t)/'sys'
 s.mkdir()
 put(Path(t)/'proc/sys/kernel/random/boot_id','test')
 base=s/'bus/pci/devices'
 p=base/'0000:03:00.0'
 d=p/'0000:04:00.0'
 put(p/'current_link_width','0')
 assert inspect(s)['state']=='link down'
 put(p/'current_link_width','1')
 (base/d.name).symlink_to(d)
 put(d/'vendor','0x15b7')
 put(d/'device','0x5765')
 assert inspect(s)['state']=='unidentified'
 put(d/'vendor','0x10ec')
 c=d/'nvme/nvme0'
 put(c/'state','live')
 put(c/'model','Controller')
 put(c/'firmware_rev','10000000')
 assert inspect(s)['state']=='service identity'
 put(c/'model','WD_BLACK SN770')
 put(c/'nvme0n1/size','1000215216')
 assert inspect(s)['state']=='unidentified'
 put(c/'model','ADATA SX6000PNP')
 assert inspect(s)['state']=='capacity candidate only'
 put(c/'nvme0n1/size','516096')
 assert inspect(s)['state']=='unidentified'
 put(c/'model','Realtek_nvme')
 put(c/'nvme0n1/size','1000215216')
 assert inspect(s)['state']=='unidentified'
 put(c/'firmware_rev','VC400622')
 assert inspect(s)['state']=='capacity candidate only'
 print('8 checks passed')
