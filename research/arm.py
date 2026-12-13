from pathlib import Path
from struct import pack, pack_into, unpack_from

p=Path(__file__).parent
name="input/banka1-llf-allocation-state5.ram"
image=bytearray((p.parent/"count-1662-dry-20261212"/name).read_bytes())
origin=bytes(image)
zero,v0,a0,a1,a2,a3,t0,t1,t2,t3,t4,t5,s0,s1,s2,s3,s4,s5,s6,sp,ra = 0,2,4,5,6,7,8,9,10,11,12,13,16,17,18,19,20,21,22,29,31
base=0x80220000
media=0x80236000
builder, digest, decode = 0x80235a00,0x80235d00,0x80235e00
staged, table = 0xacfd4000,0xad088000
source, dma, side, read_side = 0xacfb8000,0xacfb0000,0xacfc0000,0xacfc0040
evidence, per_page = 0xacfb4400,0xacfb5000
read_wrapper=0x80133c80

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

def put_file(off,words):
    raw=pack(f"<{len(words)}I",*words)
    assert not any(image[off:off+len(raw)])
    image[off:off+len(raw)]=raw

def put(a,words):
    put_file(0x38000+a-base,words)

def r(s,t,d,f,sh=0):
    return s<<21|t<<16|d<<11|sh<<6|f

route=[op(4,s2,0,3),add(t1,0,1),op(12,s2,t1,0x1ff),add(a1,0,1),
       sw(t1,sp,0x10),jump(0x80120308),0xf]
assert unpack_from("<5I",image,0x34780)==(0x26490001,0xafa90010,0x0f,jump(0x80120308),0)
assert not any(image[0x34794:0x3479c])
pack_into("<7I",image,0x34780,*route)

code=[sw(zero,sp,0x48)]
labels={}
branches=[]
links=[]
def label(name):
    labels[name]=len(code)

def branch(c,s,t,name):
    branches.append((len(code),name))
    code.extend((op(c,s,t,0),0))

def call(address):
    if isinstance(address,str):
        links.append((len(code),address))
        code.extend((0,0))
    else:
        code.extend((jump(address,True),0))

def equal(t,value):
    code.extend(const(t2,value))
    branch(5,t,t2,"exit")

def state(value):
    code.extend((add(t1,zero,value),sw(t1,s1,4),0xf))

def match(a,b,length,fail):
    code.extend(a+b+[add(a2,zero,length//4)])
    name=f"compare_{len(code)}"
    label(name)
    code.extend((lw(t0,a0,0),lw(t1,a1,0)))
    branch(5,t0,t1,fail)
    code.extend((add(a0,a0,4),add(a1,a1,4),add(a2,a2,-1)))
    branch(5,a2,zero,name)

code += const(s1,evidence)+const(t0,0xacfb4200)
for off,value in ((0,0x32444252),(4,5),(8,448),(0x10,0xfcfa43ed),(0x14,0x60c1cc2e)):
    code += [lw(t1,t0,off)]
    equal(t1,value)
code += const(t1,0x4d454431)+[lw(t2,s1,0)]
branch(4,t1,t2,"exit")
code += [sw(t1,s1,0),sw(zero,s1,8),sw(zero,s1,0xc),sw(zero,s1,0x10),sw(zero,s1,0x14),sw(zero,s1,0x18),sw(zero,s1,0x1c)]
state(1)
code += [sw(t1,sp,0x48),sw(zero,s1,0x38)]

code += [add(s0,zero,447)]
call("prepare")
branch(5,v0,zero,"exit")
code += [add(s2,zero,0x5bf)]
call("read")
equal(v0,0x6fbf0000)
match(const(a0,source),const(a1,dma),0x4000,"exit")
code += const(t0,read_side)+[lw(t1,t0,0)]
equal(t1,0xfffffff3)
code += [lw(t1,t0,4)]
equal(t1,447)
state(2)

code += const(t0,0xacfb4000)+[lw(t1,t0,8)]
equal(t1,1)
code += [lw(t1,t0,0xc)]
equal(t1,5)
for i,w in enumerate(unpack_from("<5I",(p/"modeled-candidate-erase.bin").read_bytes())):
    code += [lw(t1,t0,0x40+i*4)]
    equal(t1,w)
code += [add(a0,zero,1),add(a1,zero,5)]
call(0x802252ec)
branch(5,v0,zero,"exit")
state(3)
code += [add(a0,zero,1)]+const(a1,0xacfb4040)+[add(a2,zero,5)]
call(0x8022534c)
code += [sw(v0,s1,0x20),sw(zero,sp,0x30),add(a0,sp,0x30),add(a1,zero,0x6b01)]
call(0x80225a00)
code += [sw(v0,s1,0x24),lw(t1,sp,0x30),sw(t1,s1,0x28)]
branch(5,v0,zero,"exit")
equal(t1,0x6b010000)
state(4)
for rank,tag,off in ((0x1000,0x7e000600,0x2c),(0x1001,0x7e010600,0x30),(0x11bf,0x7fbf0600,0x34)):
    code += [add(s2,zero,rank)]
    call("read")
    code += [sw(v0,s1,off)]
    equal(v0,tag)
state(5)
code += [add(s0,zero,0),add(s4,zero,5)]+const(s6,per_page)
label("mode")
code += [add(a0,s4,0)]
call(0x80222c78)
code += const(t0,0x80200000)+[op(36,t0,t1,0x557b)]
branch(5,t1,s4,"exit")
code += [op(37,t0,t1,0x5510),add(t3,zero,0x08a0),op(4,s0,zero,2),0,add(t3,zero,0x08ec)]
branch(5,t1,t3,"exit")
for inst,off,value in ((36,0x5516,3),(37,0x6e76,0xc5),(35,0x6dd8,0)):
    code += [op(inst,t0,t1,off)]
    equal(t1,value)
state(6)

label("page")
code += [sw(s0,s1,0x18),sw(s0,s6,0),sw(zero,s6,4),sw(zero,s6,8),sw(zero,s6,12),sw(zero,s6,16),sw(zero,s6,20)]
call("prepare")
branch(5,v0,zero,"exit")
code += const(a0,source)+const(a1,dma)+[add(a2,zero,4096)]
label("payload_copy")
code += [lw(t0,a0,0),sw(t0,a1,0),add(a0,a0,4),add(a1,a1,4),add(a2,a2,-1)]
branch(5,a2,zero,"payload_copy")
code += const(a0,side)+[add(a1,zero,16),add(t0,zero,-14),op(4,s0,zero,2),0,add(t0,zero,-13)]
label("side_fill")
code += [sw(t0,a0,0),add(a0,a0,4),add(a1,a1,-1)]
branch(5,a1,zero,"side_fill")
branch(4,s0,zero,"cache")
code += const(t0,side)+[sw(s0,t0,4)]
label("cache")
for addr,length in ((dma,0x4000),(side,64)):
    code += const(a0,addr)+[add(a1,zero,length)]
    call(0x8012eaec)
call(0x8012eb44)

code += const(t0,0x80200000)+[op(13,s0,t1,0x6800),op(41,t0,t1,0x5530)]
code += const(t0,0xacfb4200)+[sw(zero,t0,0x58),sw(zero,t0,0x5c)]
for j,v in enumerate((0,0x0cfb0000,0x4000,0x0cfc0000,64,1)):
    code+=(const(t1,v) if j else [add(t1,s0,0)])+[sw(t1,sp,0x10+j*4)]
code += [add(a0,zero,2),add(a1,zero,1),add(a2,zero,0),add(a3,zero,3)]
call(builder)
code += const(t0,0xacfb4200)+[lw(t1,t0,0x58)]
equal(t1,1)
code += [lw(t1,t0,0x5c)]
equal(t1,13)
code += [r(zero,s0,t0,0,2),r(zero,s0,t1,0,4),r(t0,t1,t0,0x21),r(zero,s0,t1,0,5),r(t0,t1,t0,0x21)]
match(const(a0,table+0xe00)+[r(a0,t0,a0,0x21)],const(a1,0xacfb4280),52,"exit")
code += [add(a0,zero,1),add(a1,zero,13)]
call(0x802252ec)
branch(5,v0,zero,"exit")
code += [add(t1,s0,1),sw(t1,s1,8),0xf,add(a0,zero,1)]+const(a1,0xacfb4280)+[add(a2,zero,13)]
call(0x8022534c)
code += [sw(v0,s6,4),sw(zero,sp,0x30),add(a0,sp,0x30),op(13,s0,a1,0x6800)]
call(0x80225a00)
code += [sw(v0,s6,8),lw(t1,sp,0x30),sw(t1,s6,0xc)]
branch(5,v0,zero,"exit")
code += [op(13,s0,t2,0x6800),r(zero,t2,t2,0,16)]
branch(5,t1,t2,"exit")
code += [add(t1,s0,1),sw(t1,s1,0xc),op(13,s0,s2,0x8000)]
call("read")
code += [sw(v0,s6,0x10),op(13,s0,t2,0xee00),r(zero,t2,t2,0,16)]
branch(5,v0,t2,"exit")
match(const(a0,source),const(a1,dma),0x4000,"exit")
code += const(a0,side)+const(a1,read_side)+[add(a2,zero,16)]
label("side_cmp")
code += [lw(t0,a0,0),lw(t1,a1,0),op(12,a2,t2,3),add(t3,zero,1),op(5,t2,t3,2),0,add(t0,zero,0)]
branch(5,t0,t1,"exit")
code += [add(a0,a0,4),add(a1,a1,4),add(a2,a2,-1)]
branch(5,a2,zero,"side_cmp")
code += [add(t1,zero,1),sw(t1,s6,0x14),add(s0,s0,1),sw(s0,s1,0x10),add(s6,s6,24),0xf,add(t0,zero,448)]
branch(4,s0,t0,"complete")
code += [add(t0,zero,1)]
branch(5,s0,t0,"page")
code += [add(s4,zero,3)]
branch(4,zero,zero,"mode")

label("complete")
state(7)
label("exit")
code += [lw(t1,sp,0x48)]
branch(4,t1,zero,"return")
code += const(t1,0x5445524d)+[sw(t1,s1,0x38),0xf]
label("return")
for register in range(s0,s6+1):
    code+= [lw(register,sp,0x78-4*(register-s0))]
code += [lw(19,sp,0x94),lw(18,sp,0x98),lw(ra,sp,0xa4),add(v0,zero,0),0x03e00008,add(sp,sp,0xa8)]

label("read")
code += [sw(ra,sp,0x44)]
call(read_wrapper)
code += const(t0,0xa0133c00)+[lw(t1,t0,0x14),lw(t2,t0,0x24),add(t3,zero,2)]
branch(5,t1,zero,"read_fail")
branch(5,t2,t3,"read_fail")
code += [lw(v0,t0,0x18),lw(ra,sp,0x44),0x03e00008,0]
label("read_fail")
code += [lw(ra,sp,0x44),0x03e00008,add(v0,zero,-1)]

label("prepare")
code += [sw(ra,sp,0x44),r(zero,s0,t0,0,3)]+const(t1,table)+[r(t0,t1,s5,0x21),lw(t1,s5,0)]
code += const(t0,0x7fffffff)+[r(t1,t0,t0,0x24)]+const(t2,0xb4000)+[r(t0,t2,t2,0x2b)]
branch(4,t2,zero,"prep_fail")
code += [op(12,t0,t2,3)]
branch(5,t2,zero,"prep_fail")
code += const(a0,staged)+[r(a0,t0,a0,0x21)]
branch(1,t1,1,"raw")
code += const(a1,source)+const(a2,table)
call(decode)
branch(5,v0,zero,"prep_fail")
branch(4,zero,zero,"prepared")
label("raw")
code += [add(t1,a0,0x4000)]+const(t2,table)+[r(t2,t1,t2,0x2b)]
branch(5,t2,zero,"prep_fail")
code += const(a1,source)+[add(a2,zero,4096)]
label("raw_copy")
code += [lw(t0,a0,0),sw(t0,a1,0),add(a0,a0,4),add(a1,a1,4),add(a2,a2,-1)]
branch(5,a2,zero,"raw_copy")
label("prepared")
code += const(a0,source)+[add(a1,zero,0x4000)]
call(digest)
code += [lw(t1,s5,4)]
branch(5,v0,t1,"prep_fail")
code += [lw(ra,sp,0x44),0x03e00008,add(v0,zero,0)]
label("prep_fail")
code += [lw(ra,sp,0x44),0x03e00008,add(v0,zero,1)]

for pos,key in branches:
    code[pos]|=(labels[key]-pos-1)&0xffff
for pos,key in links:
    code[pos]=jump(media+4*labels[key],True)
assert media+len(code)*4<0x80237000
put(media,code)
anchor=pack("<7I",add(t1,zero,5),sw(t1,s1,4),0xf,lw(s0,sp,0x78),lw(s1,sp,0x74),lw(s2,sp,0x70),lw(s3,sp,0x6c))
offset=origin.index(anchor,0x4d200,0x4da00)
pack_into("<2I",image,offset+12,jump(media),0)
for guard in (0x16564,0x161fc,0xcfd4,0x1e7e0,0x4203c,0x20494):
    assert unpack_from("<2I",image,guard)==(0x03e00008,0x24022040)
(p/name).write_bytes(image)
