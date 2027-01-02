import sys
src,out,seed,fault=sys.argv[1],sys.argv[2],int(sys.argv[3],0),len(sys.argv)>4
d=bytearray(open(src,'rb').read()); assert len(d)>=0x4000 and not set(d[0x4000:])-{0,255}, 'code past bank 0'
d=d[:0x4000]+bytearray(0x3c000)
for b in range(1,16):
    for a in range(0x4000): h=0x40+(a>>8); d[b*0x4000+a]=(a&255)^(h*3&255)^(b*29&255)^seed
d[0x147]=0x19; d[0x148]=3; d[0x149]=0
d[0x14d]=(-sum(d[0x134:0x14d])-25)&255
d[0x14e:0x150]=b'\0\0'; c=sum(d)&0xffff; d[0x14e]=c>>8; d[0x14f]=c&255
if fault:
    for b in (1,5,9,13): d[b*0x4000+0x3ffe:b*0x4000+0x4000]=b'\x12\x34'
open(out,'wb').write(d)
