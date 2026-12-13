from pathlib import Path
import json,re
def get(path):
 return path.read_text().strip()
def inspect(root):
 port='0000:03:00.0'
 endpoint='0000:04:00.0'
 base=root/'bus/pci/devices'
 d=base/endpoint
 p=base/port
 out={'boot':get(root/'../proc/sys/kernel/random/boot_id'),'slot':endpoint,'state':'unidentified'}
 if not p.exists():return out
 out['width']=get(p/'current_link_width')
 if not d.exists():
  out['state']='link down' if out['width']=='0' else 'missing endpoint'
  return out
 out['path']=str(d.resolve())
 out['ids']=[get(d/x) for x in ('vendor','device')]
 if d.resolve().parent!=p.resolve() or out['ids']!=['0x10ec','0x5765']:return out
 ctrls=list((d/'nvme').glob('nvme[0-9]*'))
 if len(ctrls)!=1:return out
 c=ctrls[0]
 if not re.fullmatch('nvme[0-9]+',c.name):return out
 out.update(controller=c.name,model=get(c/'model'),firmware=get(c/'firmware_rev'),driver=get(c/'state'))
 if out['driver']!='live':return out
 ns={n.name:int(get(n/'size'))*512 for n in c.iterdir() if re.fullmatch(c.name+r'n[0-9]+',n.name)}
 out['namespace_bytes']=ns
 if out['model']=='Controller' and out['firmware']=='10000000':
  out['state']='service identity'
 elif ('SX6000PNP' in out['model'].upper() or (out['model'],out['firmware'])==('Realtek_nvme','VC400622')) and list(ns.values())==[512110190592]:
  out['state']='capacity candidate only'
 return out
if __name__=='__main__':print(json.dumps(inspect(Path('/sys'))))
