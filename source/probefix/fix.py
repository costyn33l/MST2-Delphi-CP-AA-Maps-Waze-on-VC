"""probe.so of tetesh/mst2-delphi-mod 1.0.3 without Thumb code: fix.py <in> <out>. Knows the files for MU0879 and MU0883 (menu bank aid-12), refuses any other."""
import struct,subprocess,sys,hashlib,os,re
src,dst=sys.argv[1:3]; here=os.path.dirname(os.path.abspath(__file__)); f=bytearray(open(src,'rb').read())
SHIFT={'b6ccc183254d2c4dc31dc446d852edf43e587991075d1af329396aafc599160f':0,'061cafc55c7962f3fb07ab086912e9e28d8842b3e04ec721835470a158c03eb5':8}.get(hashlib.sha256(f).hexdigest())
assert SHIFT is not None,'another probe.so'
LO,HI=0x1fcb0+SHIFT,0x20070+SHIFT; OLD={0x1fcb0+SHIFT:'uidiv',0x1ff0c+SHIFT:'uidivmod',0x1ff28+SHIFT:'uldivmod'}      # file offset = address in this segment
P='arm-none-eabi-'; o=dst+'.o'; e=dst+'.elf'; b=dst+'.bin'
subprocess.run([P+'gcc','-c','-marm','-march=armv7-a','-o',o,here+'/div.S'],check=True); subprocess.run([P+'ld','-Ttext=%#x'%LO,'-e',str(LO),'-o',e,o],check=True); subprocess.run([P+'objcopy','-O','binary','-j','.text',e,b],check=True)
new=open(b,'rb').read(); sym={w[2]:int(w[0],16) for w in (l.split() for l in subprocess.run([P+'nm',e],capture_output=True,text=True).stdout.splitlines())}
assert LO+len(new)==sym['over']<=HI
sites=0
for a in range(0x3ee8,LO,4):
    w=struct.unpack_from('<I',f,a)[0]
    if w>>25!=0x7d: continue
    i=w&0xffffff; i-=(i>>23)<<24; t=a+8+i*4+((w>>24&1)<<1)
    assert t in OLD,(hex(a),hex(t))         # every switch to Thumb in this file goes to one of the three
    struct.pack_into('<I',f,a,0xeb000000|((sym[OLD[t]]-a-8)>>2&0xffffff)); sites+=1
assert sites==26,sites
f[LO:HI]=new+struct.pack('<I',0xe12fff1e)*((HI-LO-len(new))//4)
open(dst,'wb').write(f)
for x in (o,e,b): os.remove(x)
print('probe.so:',sites,'calls,',len(new),'of',HI-LO,'bytes')
