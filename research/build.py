from pathlib import Path
from struct import pack, pack_into, unpack_from

p=Path(__file__).parent
name="input/banka1-llf-allocation-state5.ram"
image=bytearray((p.parent/"formatter-boot-copy-erase-dry-20261210"/name).read_bytes())
stock=(p.parent/"banka1-llf-system-block-trace.ram").read_bytes()
packed=(p/"input/bank_imem.ram").read_bytes()
payload=packed[:0xb4000]
table=packed[0xb4000:0xba900]
assert len(packed)==0xcc000 and len(table)==0x6900
zero,v0,a0,a1,a2,a3,t0,t1,t2,t3,t4,t5,s0,s1,s2,s3,s4,s5,s6,sp,ra = 0,2,4,5,6,7,8,9,10,11,12,13,16,17,18,19,20,21,22,29,31
region=0x80235200
first_file_offset=0x4d200
entry, builder, recorder, checksum = region, region+0x800, region+0xa40, region+0xb00
erase_record, log = 0xacfb4000, 0xacfb4200
table_location, payload_location=0xad088000,0xacfd4000
decode=region+0xc00

def op(c,s,t,v):
    return c<<26|s<<21|t<<16|v&0xffff

def add(t,s,i):
    return op(9,s,t,i)

def lw(t,s,i):
    return op(35,s,t,i)

def sw(t,s,i):
    return op(43,s,t,i)

def const(t,v):
    return [op(15,0,t,v>>16),op(13,t,t,v)]

def jump(a,link=False):
    return (3 if link else 2)<<26 | (a>>2)&0x03ffffff

def calls(words):
    return {((w&0x03ffffff)<<2)|0x80000000 for w in words if w>>26==3}

def put(a,words):
    offset=first_file_offset+a-region
    raw=pack(f"<{len(words)}I",*words)
    assert not any(image[offset:offset+len(raw)])
    image[offset:offset+len(raw)]=raw
    return a+len(raw)

def fnv(data):
    value=0x811c9dc5
    for byte in data:
        value=((value^byte)*0x1000193)&0xffffffff
    return value

stock_words=list(unpack_from("<130I",stock,0x47468))
assert calls(stock_words)=={0x802284f4,0x80228768,0x802287b4,0x80220e10,0x802252ec,0x8022534c}
assert stock_words[(0x8022f4d8-0x8022f468)//4]==jump(0x8022f4e8)
stock_words[(0x8022f4d8-0x8022f468)//4]=jump(builder+0x80)
i=(0x8022f624-0x8022f468)//4
stock_words[i:i+10]=[add(a0,s0,0),*const(a1,0x80205ac4),add(a2,s1,0),jump(recorder,True),0,0,0,0,0]
assert calls(stock_words)=={0x802284f4,0x80228768,0x802287b4,0x80220e10,recorder}
assert put(builder,stock_words)<recorder
rec=const(t0,log)+[sw(a0,t0,0x58),sw(a2,t0,0x5c),add(t1,zero,13),op(5,a2,t1,9),0]
rec += [add(t2,t0,0x80),lw(t3,a1,0),sw(t3,t2,0),add(a1,a1,4),add(t2,t2,4),add(t1,t1,-1),op(5,t1,zero,-6),0]
rec += [0xf,0x03e00008,add(v0,zero,0)]
assert put(recorder,rec)<checksum

digest=const(a2,0x811c9dc5)+const(a3,0x1000193)
digest += [op(36,a0,t0,0),a2<<21|t0<<16|a2<<11|0x26,a2<<21|a3<<16|0x19,a2<<11|0x12,add(a0,a0,1),add(a1,a1,-1),op(5,a1,zero,-7),0]
digest += [0x03e00008,add(v0,a2,0)]
assert put(checksum,digest)<region+0xc00

inflate=[]
inflate_marks={}
inflate_branches=[]
def ilabel(name):
    inflate_marks[name]=len(inflate)

def ibranch(c,s,t,name):
    inflate_branches.append((len(inflate),name))
    inflate.extend((op(c,s,t,0),0))

inflate+=[add(t4,a1,0),add(t1,zero,4096)]
ilabel("zero")
inflate+=[sw(zero,a1,0),add(a1,a1,4),add(t1,t1,-1)]
ibranch(5,t1,zero,"zero")
ilabel("header")
inflate+=[a0<<21|a2<<16|t0<<11|0x2b]
ibranch(4,t0,zero,"error")
inflate+=[lw(t0,a0,0),add(a0,a0,4),add(t5,zero,-1)]
ibranch(4,t0,t5,"done")
inflate+=[op(12,t0,t1,0xffff),t0<<16|t2<<11|16<<6|2]
ibranch(4,t2,zero,"error")
inflate+=[t1<<21|t2<<16|t3<<11|0x21,op(11,t3,t3,4097)]
ibranch(4,t3,zero,"error")
inflate += [t1<<16|t1<<11|2<<6,t4<<21|t1<<16|a1<<11|0x21]
ilabel("copy")
inflate+=[a0<<21|a2<<16|t0<<11|0x2b]
ibranch(4,t0,zero,"error")
inflate+=[lw(t0,a0,0),sw(t0,a1,0),add(a0,a0,4),add(a1,a1,4),add(t2,t2,-1)]
ibranch(5,t2,zero,"copy")
ibranch(4,zero,zero,"header")
ilabel("done")
inflate += [0x03e00008,add(v0,zero,0)]
ilabel("error")
inflate += [0x03e00008,add(v0,zero,1)]
for pos,key in inflate_branches:
    inflate[pos]|=(inflate_marks[key]-pos-1)&0xffff
assert put(decode,inflate)<region+0xe00

code=[add(sp,sp,-0x80),sw(ra,sp,0x7c)]
code.extend(sw(r,sp,0x78-4*(r-s0)) for r in range(s0,s6+1))
labels={}
branches=[]
def label(name):
    labels[name]=len(code)

def branch(c,s,t,name):
    branches.append((len(code),name))
    code.extend((op(c,s,t,0),0))

def call(address):
    code.extend((jump(address,True),0))

def equal(t,v):
    code.extend(const(t2,v))
    branch(5,t,t2,"exit")

def stage(v):
    code.extend((add(t1,zero,v),sw(t1,s1,4),0xf))

code+=const(s1,log)+const(t0,0xa0134a00)
for off,value in ((4,0),(8,0x6e000000),(0x18,0),(0x1c,1)):
    code+=[lw(t1,t0,off)]
    equal(t1,value)
code+=const(t0,erase_record)
for off,value in ((0,0x31535245),(4,1),(8,1),(0xc,5),(0x10,0x0820010f),(0x14,0x0cfc01c0),(0x18,0),(0x1c,0),(0x20,0x00920000),(0x24,2)):
    code+=[lw(t1,t0,off)]
    equal(t1,value)
erase=(p/"modeled-candidate-erase.bin").read_bytes()
for i,value in enumerate(unpack_from("<5I",erase)):
    code+=[lw(t1,t0,0x40+i*4)]
    equal(t1,value)
code+=const(t1,0x32444252)+[sw(t1,s1,0),sw(zero,s1,8),sw(zero,s1,0xc)]
stage(1)
for address,raw,off in ((payload_location,payload,0x10),(table_location,table,0x14)):
    code+=const(a0,address)+const(a1,len(raw))
    call(checksum)
    code+=[sw(v0,s1,off)]
    equal(v0,fnv(raw))
stage(2)

code+=const(s2,table_location)+const(s3,table_location+0xe00)+[add(s0,zero,0),add(s4,zero,5),add(s5,zero,-1)]
label("mode")
code+=[add(a0,s4,0)]
call(0x80222c78)
code+=const(t0,0x80200000)+[op(36,t0,t1,0x557b),sw(t1,s1,0x18)]
branch(5,t1,s4,"exit")
code+=[op(37,t0,t1,0x5510),sw(t1,s1,0x1c),add(t3,zero,0x08a0),op(4,s0,zero,2),0,add(t3,zero,0x08ec)]
branch(5,t1,t3,"exit")
code+=[op(36,t0,t1,0x5516)]
equal(t1,3)
code+=[op(37,t0,t1,0x6e76)]
equal(t1,0xc5)
stage(3)

label("page")
code+=[sw(s0,s1,0xc),lw(t1,s2,0)]
branch(4,t1,s5,"page_digest")
code+=[add(s5,t1,0)]+const(t0,0x7fffffff)+[t1<<21|t0<<16|t1<<11|0x24]
code+=const(t0,0xb4000)+[t1<<21|t0<<16|t2<<11|0x2b]
branch(4,t2,zero,"exit")
code+=[op(12,t1,t2,3)]
branch(5,t2,zero,"exit")
code+=const(a0,payload_location)+[a0<<21|t1<<16|a0<<11|0x21]
branch(1,s5,1,"raw_page")
code+=const(a1,0xacfb0000)+const(a2,table_location)
call(decode)
branch(5,v0,zero,"exit")
code+=const(a0,0xacfb0000)
branch(4,zero,zero,"hash_page")
label("raw_page")
code += [add(t1,a0,0x4000)]+const(t2,table_location)+[t2<<21|t1<<16|t2<<11|0x2b]
branch(5,t2,zero,"exit")
label("hash_page")
code+=[add(a1,zero,0x4000)]
call(checksum)
code+=[add(s6,v0,0)]
label("page_digest")
code+=[lw(t1,s2,4),sw(s6,s1,0x20)]
branch(5,s6,t1,"exit")

code+=const(t0,0x80200000)+[op(13,s0,t1,0x6800),op(41,t0,t1,0x5530),sw(zero,s1,0x58),sw(zero,s1,0x5c)]
for j,v in enumerate((0,0x0cfb0000,0x4000,0x0cfc0000,0x40,1)):
    code+=(const(t1,v) if j else [add(t1,s0,0)])+[sw(t1,sp,0x10+j*4)]
code+=[add(a0,zero,2),add(a1,zero,1),add(a2,zero,0),add(a3,zero,3)]
call(builder)
code+=[lw(t1,s1,0x58)]
equal(t1,1)
code+=[lw(t1,s1,0x5c)]
equal(t1,13)
code+=[add(a0,s3,0),add(a1,s1,0x80),add(a2,zero,13)]
label("compare")
code+=[lw(t0,a0,0),lw(t1,a1,0)]
branch(5,t0,t1,"exit")
code+=[add(a0,a0,4),add(a1,a1,4),add(a2,a2,-1)]
branch(5,a2,zero,"compare")
code+=[add(s0,s0,1),sw(s0,s1,8),add(s2,s2,8),add(s3,s3,52),add(t0,zero,448)]
branch(4,s0,t0,"complete")
code+=[add(t0,zero,1)]
branch(5,s0,t0,"page")
code+=[add(s4,zero,3)]
branch(4,zero,zero,"mode")

label("complete")
stage(5)
label("exit")
code.extend(lw(r,sp,0x78-4*(r-s0)) for r in range(s0,s6+1))
code+=[lw(ra,sp,0x7c),lw(19,sp,0x94),lw(18,sp,0x98),lw(ra,sp,0xa4),add(v0,zero,0),0x03e00008,add(sp,sp,0xa8)]
for pos,key in branches:
    code[pos]|=(labels[key]-pos-1)&0xffff
assert put(entry,code)<builder
assert calls(code)=={checksum,0x80222c78,builder,decode}

epilogue=pack("<6I",lw(19,sp,0x14),lw(18,sp,0x18),lw(ra,sp,0x24),add(v0,zero,0),0x03e00008,add(sp,sp,0x28))
offset=image.index(epilogue,0x35200,0x35400)
pack_into("<2I",image,offset,jump(entry),0)
for guard in (0x16564,0x161fc,0xcfd4,0x1e7e0,0x4203c,0x20494):
    assert unpack_from("<2I",image,guard)==(0x03e00008,0x24022040)
(p/name).write_bytes(image)
print(f"Payload FNV {fnv(payload):08X}, table FNV {fnv(table):08X}")
