from pathlib import Path
from struct import pack, pack_into, unpack_from

p=Path(__file__).parent
prior=p/"source"
runtime=(prior/"bank_imem.ram").read_bytes()
all_data=runtime+(prior/"repair-extra.bin").read_bytes()
table=(prior/"repair-table.bin").read_bytes()
assert len(all_data)==0xec000 and len(table)==0x6900
base=0xb4000
hole=0x37ff8
packed=bytearray(runtime[:0x4000])
encoded_offsets={runtime[:0x4000]:0}
entries=bytearray()
for page in range(448):
    off,digest=unpack_from("<2I",table,page*8)
    data=all_data[off:off+0x4000]
    assert len(data)==0x4000
    if data not in encoded_offsets:
        runs=[]
        for i,v in enumerate(unpack_from("<4096I",data)):
            if v:
                if not runs or i>runs[-1][1]+2:
                    runs.append([i,i])
                else:
                    runs[-1][1]=i
        encoded=b"".join(pack("<2H",a,b-a+1)+data[4*a:4*(b+1)] for a,b in runs)+pack("<I",0xffffffff)
        sparse=len(encoded)<len(data)
        chunk=encoded if sparse else data
        if len(packed)<=hole<len(packed)+len(chunk):
            packed.extend(bytes(hole+4-len(packed)))
            packed[hole:hole+4]=runtime[hole:hole+4]
        encoded_offsets[data]=len(packed)|(0x80000000 if sparse else 0)
        packed.extend(chunk)
    entries.extend(pack("<2I",encoded_offsets[data],digest))

assert len(packed)<base and packed[hole:hole+4]==b"5IBS"
assert packed[:0x4000]==runtime[:0x4000]
packed.extend(bytes(base-len(packed)))
packed.extend(entries+table[0xe00:])
packed.extend(bytes(0xcc000-len(packed)))
assert len(packed)==0xcc000
for page in range(448):
    old_offset,_=unpack_from("<2I",table,page*8)
    offset,digest=unpack_from("<2I",packed,base+page*8)
    if offset&0x80000000:
        offset&=0x7fffffff
        decoded=bytearray(0x4000)
        while True:
            start,count=unpack_from("<2H",packed,offset)
            offset+=4
            if (start,count)==(0xffff,0xffff):
                break
            assert 0<count and start+count<=4096
            decoded[start*4:(start+count)*4]=packed[offset:offset+count*4]
            offset+=count*4
            assert offset<=base
    else:
        decoded=packed[offset:offset+0x4000]
    assert decoded==all_data[old_offset:old_offset+0x4000]
(p/"input/bank_imem.ram").write_bytes(packed)
print(f"Packed {len(encoded_offsets)} unique pages. Exact parity for all 448. Table at +{base:05X}")
