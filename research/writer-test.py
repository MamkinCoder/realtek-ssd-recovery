from functools import lru_cache
from pathlib import Path
from struct import pack, unpack_from
from unicorn import Uc, UC_ARCH_MIPS, UC_HOOK_CODE, UC_MODE_LITTLE_ENDIAN, UC_MODE_MIPS32
from unicorn import mips_const as reg

p=Path(__file__).parent
work=p.parent
image=(p/"input/banka1-llf-allocation-state5.ram").read_bytes()
packed=(p/"input/bank_imem.ram").read_bytes()
erase=(p/"modeled-candidate-erase.bin").read_bytes()
table=packed[0xb4000:0xba900]
original=work/"count-1662-dry-20261212/source"
runtime=(original/"bank_imem.ram").read_bytes()+(original/"repair-extra.bin").read_bytes()
offsets=(original/"repair-table.bin").read_bytes()
data_by_page=[]
for ordinal in range(448):
    off=unpack_from("<I",offsets,8*ordinal)[0]
    data_by_page.append(runtime[off:off+0x4000])
geometry=(work/"formatter-live-block-map-20261210/decoded.txt").read_text().split("Geometry and remap inputs\n")[1]

@lru_cache(maxsize=64)
def fnv(data):
    h=0x811c9dc5
    for b in data:
        h=((h^b)*0x1000193)&0xffffffff
    return h

def side_for(page):
    return pack("<16I",*([0xfffffff2]*16)) if page==0 else pack("<16I",0xfffffff3,page,*([0xfffffff3]*14))

for rank,bank,page in ((0,7,1),(0x5bf,1,447),(0x1000,1,0),(0x81bf,1,447)):
    cpu=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
    cpu.mem_map(0x130000,0x10000)
    cpu.mem_map(0x208000,0x1000)
    cpu.mem_write(0x134780,image[0x34780:0x3479c])
    cpu.reg_write(reg.UC_MIPS_REG_S2,rank)
    cpu.reg_write(reg.UC_MIPS_REG_A1,7)
    cpu.reg_write(reg.UC_MIPS_REG_A3,3)
    cpu.reg_write(reg.UC_MIPS_REG_SP,0x80208000)
    cpu.emu_start(0x80134780,0x80120308,count=16)
    assert cpu.reg_read(reg.UC_MIPS_REG_PC)==0x80120308
    assert (cpu.reg_read(reg.UC_MIPS_REG_A1),cpu.reg_read(reg.UC_MIPS_REG_A3),unpack_from("<I",cpu.mem_read(0x208010,4))[0])==(bank,3,page)

cases=(
    ("bad-dry",0,0,0,0),("wrong-old-page",0,0,0,1),("erase-error",1,0,0,3),
    ("blank-error",1,0,0,4),("wrong-descriptor",1,0,0,6),
    ("program-error",1,1,0,6),("read-error",1,2,1,6),("good",1,448,448,7),
)
for case,erases,written,verified,stage in cases:
    cpu=Uc(UC_ARCH_MIPS,UC_MODE_MIPS32|UC_MODE_LITTLE_ENDIAN)
    for a,n in ((0x100000,0x40000),(0x200000,0x60000),(0x0cfb0000,0x130000)):
        cpu.mem_map(a,n)
    cpu.mem_write(0x100000,image[:0x38000])
    cpu.mem_write(0x220000,image[0x38000:])
    cpu.mem_write(0x0cfd4000,packed)
    for line in geometry.splitlines():
        if line.startswith("bank"):
            break
        a,v=(int(value,16) for value in line.split())
        cpu.mem_write(a&0x1fffffff,pack("<I",v))
    cpu.mem_write(0x205516,b"\x03")
    cpu.mem_write(0x205498,(p/"input/parser_sequencer_index_table.bin").read_bytes()[:0x78])
    cpu.mem_write(0x0cfb4200,pack("<6I",0x32444252,4 if case=="bad-dry" else 5,448,447,0xfcfa43ed,0x60c1cc2e))
    cpu.mem_write(0x0cfb4000,pack("<4I",0x31535245,1,1,5))
    cpu.mem_write(0x0cfb4040,erase)
    out=0x8013f000
    cpu.reg_write(reg.UC_MIPS_REG_RA,out)
    cpu.emu_start(0x80228244,out,count=500)
    stack=0x80208000
    cpu.reg_write(reg.UC_MIPS_REG_SP,stack)
    cpu.mem_write(0x2080a4,pack("<I",out))
    seen=[]
    pages={447:data_by_page[447] if case!="wrong-old-page" else bytes(0x4000)}
    sides={447:side_for(447)}
    modes=[]
    erased=[]
    def ret(uc,value):
        uc.reg_write(reg.UC_MIPS_REG_V0,value)
        uc.reg_write(reg.UC_MIPS_REG_PC,uc.reg_read(reg.UC_MIPS_REG_RA))

    def arg(uc,i):
        return uc.reg_read((reg.UC_MIPS_REG_A0,reg.UC_MIPS_REG_A1,reg.UC_MIPS_REG_A2)[i])

    def hook(uc,pc,length,data):
        if pc==0x80235d00:
            ret(uc,fnv(bytes(uc.mem_read(arg(uc,0)&0x1fffffff,arg(uc,1)))))
        elif pc==0x80222c78:
            mode=arg(uc,0)
            modes.append(mode)
            uc.mem_write(0x20557b,bytes([mode]))
            uc.mem_write(0x205510,pack("<H",0x08a0 if mode==5 else 0x08ec))
            ret(uc,0)
        elif pc in (0x8012eaec,0x8012eb44,0x802252ec):
            if pc==0x802252ec:
                assert arg(uc,0)==1 and arg(uc,1) in (5,13)
            ret(uc,0)
        elif pc==0x80235c40 and case=="wrong-descriptor":
            uc.mem_write((arg(uc,1)&0x1fffffff)+42,b"\xaa")
        elif pc==0x8022534c:
            assert arg(uc,0)==1
            descriptor=bytes(uc.mem_read(arg(uc,1)&0x1fffffff,arg(uc,2)*4))
            if arg(uc,2)==5:
                assert not erased and not seen and descriptor==erase
                pages.clear()
                sides.clear()
                erased.append(True)
            else:
                ordinal=len(seen)
                assert arg(uc,2)==13 and erased
                assert descriptor==table[0xe00+ordinal*52:0xe00+(ordinal+1)*52]
                actual=bytes(uc.mem_read(0x0cfb0000,0x4000))
                spare=bytes(uc.mem_read(0x0cfc0000,64))
                assert actual==data_by_page[ordinal] and spare==side_for(ordinal)
                pages[ordinal]=actual
                sides[ordinal]=spare
                seen.append(ordinal)
            ret(uc,33)
        elif pc==0x80225a00:
            tag=arg(uc,1)
            assert tag==(0x6800|seen[-1]) if seen else tag==0x6b01
            error=case=="erase-error" and not seen or case=="program-error" and bool(seen)
            uc.mem_write(arg(uc,0)&0x1fffffff,pack("<I",tag<<16|int(error)*0x442))
            ret(uc,0)
        elif pc==0x80133c80:
            rank=uc.reg_read(reg.UC_MIPS_REG_S2)
            page=rank&0x1ff
            status=0 if page in pages else 0x600
            if case=="blank-error" and rank==0x1001:
                status=0x442
            data=pages.get(page,bytes(0x4000))
            if case=="read-error" and rank==0x8001:
                data=bytes(0x4000)
            spare=bytearray(sides.get(page,bytes(64)))
            for i in (3,7,11,15):
                spare[i*4:i*4+4]=bytes(4)
            uc.mem_write(0x0cfb0000,data)
            uc.mem_write(0x0cfc0040,bytes(spare))
            uc.mem_write(0x133c14,pack("<5I",0,(0x6e00|rank)<<16|status,0,0,2))
            ret(uc,0)
    for pc in (0x80235d00,0x80222c78,0x8012eaec,0x8012eb44,0x802252ec,0x80235c40,0x8022534c,0x80225a00,0x80133c80):
        cpu.hook_add(UC_HOOK_CODE,hook,begin=pc,end=pc)
    cpu.emu_start(0x80236000,out,count=90000000)
    assert cpu.reg_read(reg.UC_MIPS_REG_PC)==out, (case,cpu.reg_read(reg.UC_MIPS_REG_PC))
    magic,ended,issued,completed,passed=unpack_from("<5I",cpu.mem_read(0x0cfb4400,20))
    assert (len(erased),issued,passed,ended)==(erases,written,verified,stage), (case,len(erased),issued,passed,ended)
    assert seen==list(range(issued))
    if case=="good":
        assert modes==[5,3] and completed==448
    print(case,erases,issued,completed,passed,ended)
