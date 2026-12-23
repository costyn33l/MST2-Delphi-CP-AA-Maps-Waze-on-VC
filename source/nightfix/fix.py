"""libcp111-hooks.so of tetesh/mst2-delphi-mod 1.0.3 with night.c: night mode and size of the cluster display: fix.py <in> <out>. Refuses any other file."""
import struct,subprocess,sys,hashlib,os
src,dst=sys.argv[1:3]; here=os.path.dirname(os.path.abspath(__file__)); f=bytearray(open(src,'rb').read())
assert hashlib.sha256(f).hexdigest()=='11c4ceb474777050969919262d920b9efe926e48b3e695f00d753272288f2e71','another libcp111-hooks.so'
P='arm-none-eabi-'; CODE=0x26480; END=0x27000; CUT=0x26478; PAGE=0x1000; STATE=0x12b8f0
o,e,b=dst+'.o',dst+'.elf',dst+'.bin'
subprocess.run([P+'gcc','-c','-marm','-mcpu=cortex-a8','-mfloat-abi=soft','-mno-unaligned-access','-O2','-ffreestanding','-fno-builtin','-fPIC','-fno-short-enums','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-Wall','-Wextra','-Werror','-std=gnu11','-o',o,here+'/night.c'],check=True)
assert 'R_ARM_ABS32' not in subprocess.run([P+'readelf','-rW',o],capture_output=True,text=True).stdout,'an address that nobody would relocate'
syms={'send_command':0x8ad4,'try_scene':0x9738,'stock_command':0x7adc,'lib_open':0x3994,'lib_read':0x3694,'lib_close':0x3a48,'lib_write':0x3568,'stock_offer':0x7130,'lib_dlopen':0x36c4,'lib_dlsym':0x3730,'night_state':STATE}
script=dst+'.ld'; open(script,'w').write(''.join('%s = %#x;\n'%kv for kv in syms.items())+'SECTIONS { . = %#x; .text : { *(.text*) *(.rodata*) *(.data.rel.ro*) } .bad : { *(.data*) *(.bss*) *(.got*) *(COMMON) } /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) } }\n'%CODE)
subprocess.run([P+'ld','-T',script,'-e',str(CODE),'-o',e,o],check=True); subprocess.run([P+'objcopy','-O','binary','-j','.text',e,b],check=True)
code=open(b,'rb').read(); nm={w[2]:int(w[0],16) for w in (l.split() for l in subprocess.run([P+'nm',e],capture_output=True,text=True).stdout.splitlines()) if len(w)==3}
sec=subprocess.run([P+'readelf','-SW',e],capture_output=True,text=True).stdout; assert ' .bad ' not in sec or [l for l in sec.splitlines() if ' .bad ' in l][0].split()[6 if '[ ' in sec else 5] in('000000','0'),'the addition may not have data of its own'
assert b'$t' not in open(e,'rb').read() and CODE+len(code)<=END,len(code)
def branch(a,old,new):
    want=0xeb000000|((old-a-8)>>2&0xffffff); assert struct.unpack_from('<I',f,a)[0]==want,hex(a); struct.pack_into('<I',f,a,0xeb000000|((new-a-8)>>2&0xffffff))
branch(0xa02c,0x9738,nm['night_tick']); branch(0xa204,0x9738,nm['night_tick']); branch(0x8aec,0x3670,nm['night_command']); branch(0x466c,0x32c8,nm['night_offer'])
# the check of the stream's picture size (800x480 only) falls away; profile, level, chroma and all other checks stay
for a,old in ((0x1f388,0x1a00000a),(0x1f394,0x1a000007),(0x1f3a0,0x1a00000a),(0x1f3ac,0x13a05001),(0x1f3b0,0x13a0e00f)):
    assert struct.unpack_from('<I',f,a)[0]==old,hex(a); struct.pack_into('<I',f,a,0xe1a00000)
# one page more in the file, so that the code segment can use the rest of its last page; no address changes
phoff,shoff=struct.unpack_from('<II',f,28); phn,=struct.unpack_from('<H',f,44); shn,=struct.unpack_from('<H',f,48)
ph=[list(struct.unpack_from('<8I',f,phoff+32*i)) for i in range(phn)]; sh=[list(struct.unpack_from('<10I',f,shoff+40*i)) for i in range(shn)]
assert ph[0][:6]==[1,0,0,0,CUT,CUT] and ph[1][:3]==[1,CUT,0x27478] and ph[1][2]+ph[1][5]==0x12b8e8 and phoff==52
fill=bytearray(PAGE); fill[CODE-CUT:CODE-CUT+len(code)]=code
ph[0][4]=ph[0][5]=END; ph[1][1]+=PAGE; ph[1][5]=STATE+16-ph[1][2]; ph[2][1]+=PAGE
for s in sh:
    if s[4]>=CUT: s[4]+=PAGE
out=f[:CUT]+fill+f[CUT:]; struct.pack_into('<I',out,32,shoff+PAGE)
for i,p in enumerate(ph): struct.pack_into('<8I',out,phoff+32*i,*p)
for i,s in enumerate(sh): struct.pack_into('<10I',out,shoff+PAGE+40*i,*s)
open(dst,'wb').write(out)
for x in (o,b,script): os.remove(x)
os.replace(e,dst+'.night.sym') if len(sys.argv)>3 else os.remove(e)
print('libcp111-hooks.so: night mode and size,',len(code),'bytes at',hex(CODE),{k:hex(v) for k,v in nm.items() if k.startswith('night_')})
