"""libcp111-hooks.so of tetesh/mst2-delphi-mod 1.0.3 with night.c: night mode and size of the cluster display, and streams that survive a bad picture: fix.py <in> <out>. Refuses any other file."""
import struct,subprocess,sys,hashlib,os
src,dst=sys.argv[1:3]; here=os.path.dirname(os.path.abspath(__file__)); f=bytearray(open(src,'rb').read())
assert hashlib.sha256(f).hexdigest()=='11c4ceb474777050969919262d920b9efe926e48b3e695f00d753272288f2e71','another libcp111-hooks.so'
P='arm-none-eabi-'; CODE=0x26480; END=0x27000; CUT=0x26478; PAGE=0x1000; STATE=0x12b8f0
zoom = os.environ.get('AANAV_WHEEL_ZOOM') == '1'
if zoom:
    # Keep both original mappings at their original virtual addresses.
    CODE = 0x12c000
    END = CODE + 2 * PAGE
o,e,b=dst+'.o',dst+'.elf',dst+'.bin'
subprocess.run([P+'gcc'] + (['-DAANAV_WHEEL_ZOOM'] if zoom else []) + ['-c','-marm','-mcpu=cortex-a8','-mfloat-abi=soft','-mno-unaligned-access','-Os','-ffreestanding','-fno-builtin','-fPIC','-ffunction-sections','-fno-short-enums','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-Wall','-Wextra','-Werror','-std=gnu11','-o',o,here+'/night.c'],check=True)
assert 'R_ARM_ABS32' not in subprocess.run([P+'readelf','-rW',o],capture_output=True,text=True).stdout,'an address that nobody would relocate'
syms={'send_command':0x8ad4,'try_scene':0x9738,'stock_command':0x7adc,'lib_open':0x3994,'lib_read':0x3694,'lib_close':0x3a48,'lib_write':0x3568,'stock_offer':0x7130,'lib_dlopen':0x36c4,'lib_dlsym':0x3730,'night_state':STATE,'stock_rx':0x38c8,'stock_feed':0x355c,'lib_errno':0x3640}
# three functions of the library that nothing calls, neither in it nor in the unit's programs (cp111_read_packet, cp111_gate_aa, cp111_trace_write):
# their places take what does not fit into the rest of the last page
SPARE=(('read_wish',0xb71c,340),('night_feed',0x1c2a0,168),('left_out',0x1de44,392))
if zoom:
    SPARE = ()
    syms['memset'] = 0x3784  # memset@plt in the pinned input
    syms['zoom_worker'] = STATE + 32
script=dst+'.ld'; open(script,'w').write(''.join('%s = %#x;\n'%kv for kv in syms.items())+'SECTIONS { '+''.join('. = %#x; .spare.%s : { *(.text.%s) } '%(a,n,n) for n,a,_ in SPARE)+'. = %#x; .text : { *(.text*) *(.rodata*) *(.data.rel.ro*) } .bad : { *(.data*) *(.bss*) *(.got*) *(COMMON) } /DISCARD/ : { *(.comment) *(.ARM*) *(.note*) } }\n'%CODE)
subprocess.run([P+'ld','-T',script,'-e',str(CODE),'-o',e,o],check=True); subprocess.run([P+'objcopy','-O','binary','-j','.text',e,b],check=True)
for n,a,room in SPARE:
    subprocess.run([P+'objcopy','-O','binary','-j','.spare.'+n,e,b+n],check=True); part=open(b+n,'rb').read(); os.remove(b+n); assert 0<len(part)<=room,(n,len(part))
    f[a:a+room]=part+b'\xfe\xde\xff\xe7'*((room-len(part))//4)      # udf: nobody comes here
code=open(b,'rb').read(); nm={w[2]:int(w[0],16) for w in (l.split() for l in subprocess.run([P+'nm',e],capture_output=True,text=True).stdout.splitlines()) if len(w)==3}
sec=subprocess.run([P+'readelf','-SW',e],capture_output=True,text=True).stdout; assert ' .bad ' not in sec or [l for l in sec.splitlines() if ' .bad ' in l][0].split()[6 if '[ ' in sec else 5] in('000000','0'),'the addition may not have data of its own'
assert b'$t' not in open(e,'rb').read() and CODE+len(code)<=END,len(code)
def branch(a,old,new):
    want=0xeb000000|((old-a-8)>>2&0xffffff); assert struct.unpack_from('<I',f,a)[0]==want,hex(a); struct.pack_into('<I',f,a,0xeb000000|((new-a-8)>>2&0xffffff))
branch(0xa02c,0x9738,nm['night_tick']); branch(0xa204,0x9738,nm['night_tick']); branch(0x8aec,0x3670,nm['night_command']); branch(0x466c,0x32c8,nm['night_offer']); branch(0x1b9e0,0x38c8,nm['night_rx']); branch(0x1ba94,0x355c,nm['night_feed'])
# the check of the stream's picture size (800x480 only) falls away; profile, level, chroma and all other checks stay
for a,old in ((0x1f388,0x1a00000a),(0x1f394,0x1a000007),(0x1f3a0,0x1a00000a),(0x1f3ac,0x13a05001),(0x1f3b0,0x13a0e00f)):
    assert struct.unpack_from('<I',f,a)[0]==old,hex(a); struct.pack_into('<I',f,a,0xe1a00000)
# one page more in the file, so that the code segment can use the rest of its last page; no address changes
phoff,shoff=struct.unpack_from('<II',f,28); phn,=struct.unpack_from('<H',f,44); shn,=struct.unpack_from('<H',f,48)
ph=[list(struct.unpack_from('<8I',f,phoff+32*i)) for i in range(phn)]; sh=[list(struct.unpack_from('<10I',f,shoff+40*i)) for i in range(shn)]
assert ph[0][:6]==[1,0,0,0,CUT,CUT] and ph[1][:3]==[1,CUT,0x27478] and ph[1][2]+ph[1][5]==0x12b8e8 and phoff==52
fill=bytearray(PAGE)
if not zoom:
    fill[CODE-CUT:CODE-CUT+len(code)]=code
ph[0][4]=ph[0][5]=0x27000
ph[1][1]+=PAGE
ph[1][5]=STATE+(128 if zoom else 32)-ph[1][2]
ph[2][1]+=PAGE
for s in sh:
    if s[4]>=CUT: s[4]+=PAGE
out=f[:CUT]+fill+f[CUT:]; struct.pack_into('<I',out,32,shoff+PAGE)
if zoom:
    # The original RX page has only a few bytes left. Put the expanded
    # program header table in its free tail and append a separate RX load.
    assert phn == 3 and ph[2][0] == 2 and STATE + 128 <= CODE
    phoff = CUT
    assert phoff + 4*32 <= ph[0][4]
    out.extend(bytes(-len(out) % PAGE))
    ph.insert(2, [1, len(out), CODE, CODE, len(code), len(code), 5, PAGE])
    out.extend(code)
    struct.pack_into('<I',out,28,phoff)
    struct.pack_into('<H',out,44,len(ph))
for i,p in enumerate(ph): struct.pack_into('<8I',out,phoff+32*i,*p)
for i,s in enumerate(sh): struct.pack_into('<10I',out,shoff+PAGE+40*i,*s)
open(dst,'wb').write(out)
for x in (o,b,script): os.remove(x)
os.replace(e,dst+'.night.sym') if len(sys.argv)>3 else os.remove(e)
print('libcp111-hooks.so: night mode and size,',len(code),'bytes at',hex(CODE),{k:hex(v) for k,v in nm.items() if k.startswith('night_')})
