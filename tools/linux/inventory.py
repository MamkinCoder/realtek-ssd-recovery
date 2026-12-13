from pathlib import Path
import json
import re

def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return None

def inventory(root):
    for device in sorted((root / 'bus/pci/devices').glob('*')):
        if (read(device/'vendor'),read(device/'device')) != ('0x10ec','0x5765'):
            continue
        controllers=[]
        for c in (device/'nvme').glob('nvme*'):
            if not re.fullmatch(r'nvme\d+',c.name):
                continue
            data={k:read(c/k) for k in ('model','firmware_rev','state')}
            data['name']=c.name
            data['namespaces']={}
            for n in c.glob(c.name+'n*'):
                sectors=read(n/'size')
                if re.fullmatch(c.name+r'n\d+',n.name) and sectors and sectors.isdecimal():
                    data['namespaces'][n.name]=int(sectors)*512
            controllers.append(data)
        yield dict(slot=device.name,width=read(device/'current_link_width'),controllers=controllers)

if __name__=='__main__':
    print(json.dumps(list(inventory(Path('/sys'))),indent=2))
