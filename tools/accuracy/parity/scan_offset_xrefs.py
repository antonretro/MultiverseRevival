"""Lists every instruction with a [reg+0x300] memory operand (Stage+0x300 = AbilityFlag) in Mario.exe, by function.
Usage: python -I scan_offset_xrefs.py <out.json>   (needs capstone + pefile; reads functions.tsv from the main checkout)
"""
import pefile,capstone,sys,json
from capstone import x86
pe=pefile.PE(r'E:/mvr_audit/orig_demo21/Mario.exe',fast_load=True)
base=pe.OPTIONAL_HEADER.ImageBase
fn=[]
for l in open(r'C:/Users/Anthony/Documents/Projects/Game-Development/MultiverseRevival/recovery/export/MarioDemo21/functions.tsv'):
    p=l.split('\t')
    if p[0]=='address':continue
    fn.append((int(p[0],16),int(p[3]),p[1]))
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32);md.detail=True
img=pe.get_memory_mapped_image()
hits={}
for a,sz,nm in fn:
    code=img[a-base:a-base+sz]
    for ins in md.disasm(code,a):
        for op in ins.operands:
            if op.type==x86.X86_OP_MEM and op.mem.disp==0x300 and op.mem.base not in (0,x86.X86_REG_ESP,x86.X86_REG_EBP):
                hits.setdefault(a,[]).append((ins.address,ins.mnemonic,ins.op_str))
json.dump({hex(k):v for k,v in hits.items()},open(sys.argv[1],'w'))
print(len(hits),'functions')
for a in sorted(hits):
    print(hex(a), len(hits[a]), '; '.join(f'{hex(x)} {m} {o}' for x,m,o in hits[a][:3]))
