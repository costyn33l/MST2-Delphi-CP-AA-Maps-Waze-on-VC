import struct,sys
from unicorn import *; from unicorn.arm_const import *
f=open(sys.argv[1],'rb').read(); B=0x40000000; uc=Uc(UC_ARCH_ARM,UC_MODE_ARM)
ph=[struct.unpack_from('<8I',f,52+32*i) for i in range(3)]
uc.mem_map(B,0x12c000)
for t,o,v,_,fs,ms,fl,al in ph:
    if t==1:
        pg=o&~0xfff; vb=v&~0xfff; n=(o+fs-pg); uc.mem_write(B+vb,f[pg:pg+((n+0xfff)&~0xfff)][:0x12c000-vb])   # as the loader maps whole pages of the file
        if ms>fs: uc.mem_write(B+v+fs,b'\0'*(ms-fs))
STK=0x50000000; uc.mem_map(STK,0x10000); H=0x51000000; uc.mem_map(H,0x10000); M=0x52000000; uc.mem_map(M,0x10000)
R=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]; log=[]; objs={}; nxt=[0x100]
def cs(a):
    s=b''
    while True:
        c=bytes(uc.mem_read(a,1)); a+=1
        if c==b'\0': return s.decode()
        s+=c
def new(x): k=nxt[0]; nxt[0]+=1; objs[k]=[x,1]; return k
def ret(v): uc.reg_write(UC_ARM_REG_R0,v&0xffffffff); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
r=lambda i:uc.reg_read(R[i])
night=['1 1840 1104 15 0\n']; now=[0]
def f_string(): ret(new(cs(r(1))))
def f_dict(): ret(new({}))
def f_get():
    d=objs[r(0)][0]; k=objs[r(1)][0]; ret(d.get(k,0))
def f_set():
    d=objs[r(0)][0]; k=objs[r(1)][0]; v=r(2); objs[v][1]+=1; d[k]=v; ret(0)
def f_release():
    def rel(k):
        o=objs[k]; o[1]-=1; assert o[1]>=0,'prea multe release'
        if o[1]==0 and isinstance(o[0],dict):
            for v in o[0].values(): rel(v)
    rel(r(0)); ret(0)
def f_send():
    d=objs[r(1)][0]; show=lambda k:{a:show(b) for a,b in objs[k][0].items()} if isinstance(objs[k][0],dict) else objs[k][0]; log.append((now[0],show(r(1)))); assert r(0)==0x777; ret(0)
F={}
def fn(i,h): F[H+16*i]=h; return H+16*i
TRUE=0x99; objs[TRUE]=['<true>',10**6]; FALSE=0x98; objs[FALSE]=['<false>',10**6]; uc.mem_write(M+0x8000,struct.pack('<I',FALSE))
cf=[0]*22; cf[0]=fn(0,f_string); cf[1]=fn(1,f_dict); cf[5]=fn(2,f_get); cf[6]=fn(3,f_set); cf[17]=fn(4,f_release); cf[21]=TRUE; cf[18]=cf[19]=1; types={dict:1,list:2,str:3,int:4}; cf[12]=fn(6,lambda:ret(types[type(objs[r(0)][0])])); cf[13]=fn(7,lambda:ret(2)); cf[14]=fn(8,lambda:ret(1))
REC=0x27ad0
uc.mem_write(B+REC+60,struct.pack('<22I',*cf)); uc.mem_write(B+REC+52,struct.pack('<I',fn(5,f_send)))
VID=M; uc.mem_write(VID+24,struct.pack('<I',0x777)); uc.mem_write(VID+1148,struct.pack('<I',1)); uc.mem_write(B+REC+0x6c8,struct.pack('<I',VID)); uc.mem_write(B+REC+0x3e0,struct.pack('<I',0x777))
uc.mem_write(VID+176,b'maps:/car/instrumentcluster\0')
def p_ok(): ret(0)
def p_uldiv():
    n=r(0)|r(1)<<32; d=r(2)|r(3)<<32; q=n//d; m=n%d
    for i,v in enumerate((q&0xffffffff,q>>32,m&0xffffffff,m>>32)): uc.reg_write(R[i],v)
    uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
def p_memset(): uc.mem_write(r(0),bytes([r(1)&255])*r(2)); ret(r(0))
trace=[None]
def p_open():
    n=cs(r(0))
    if n=='/dev/shmem/aanav.offer': assert r(1)==0x301 and r(2)==0o666; ret(10); return
    assert n=='/dev/shmem/aanav.view'; ret(9 if night[0] is not None else -1)
def p_write(): assert r(0)==10; trace[0]=bytes(uc.mem_read(r(1),r(2))).decode(); ret(r(2))
def p_read(): assert r(0)==9 and r(2)>=len(night[0]); uc.mem_write(r(1),night[0].encode()); ret(len(night[0]))
closed=[0]
def p_dlopen(): assert cs(r(0))=='libAirPlaySupport.so' and r(1)==5; ret(0x4444)
def p_dlsym(): assert r(0)==0x4444 and cs(r(1))=='kCFLBooleanFalse'; ret(M+0x8000)
def p_close(): closed[0]+=1; ret(0)
PL={0x3448:p_uldiv,0x3784:p_memset,0x38ec:p_ok,0x3820:p_ok,0x3994:p_open,0x3694:p_read,0x3a48:p_close,0x3568:p_write,0x36c4:p_dlopen,0x3730:p_dlsym}
for a,h in PL.items(): F[B+a]=h
uc.hook_add(UC_HOOK_CODE,lambda u,a,s,_:F[a]() if a in F else None)
def bl_target(a): w=struct.unpack('<I',uc.mem_read(B+a,4))[0]; i=w&0xffffff; i-=(i>>23)<<24; return a+8+4*i
tick=bl_target(0xa02c); assert tick==bl_target(0xa204); print('tick',hex(tick))
def round_(ms):
    now[0]=ms; ns=ms*1000000; uc.reg_write(R[0],VID); uc.reg_write(R[1],0xdead); uc.reg_write(R[2],ns&0xffffffff); uc.reg_write(R[3],ns>>32); uc.reg_write(UC_ARM_REG_SP,STK+0xff00); uc.reg_write(UC_ARM_REG_LR,H+0xff00)
    uc.emu_start(B+tick,H+0xff00)
def session(ms):   # a new phone session: counters of the video start at 0
    uc.mem_write(VID+0x4dc,b'\0'*8); uc.mem_write(VID+0x498,b'\0'*8)
t=5*3600*1000
session(t)
for i in range(0,70000,100): round_(t+i)
base=log[0][0]; print('pornire:',[(a-base,b['params'].get('nightMode')) for a,b in log if b['type']=='setNightMode']); print(log[1][1]); n=len(log)
night[0]='1 1840 1104 15 1\n'
for i in range(70000,75000,100): round_(t+i)
print('kick:',[(a-log[n][0],b['params']['nightMode'],b['params']['displayUUID'][:8]) for a,b in log[n:]]); n=len(log); night[0]='0 1840 1104 15 1\n'
for i in range(75000,200000,100): round_(t+i)
print('oprit din meniu: comenzi noi',len(log)-n); night[0]=None
for i in range(200000,280000,100): round_(t+i)
print('fara fisier: comenzi noi',len(log)-n); night[0]='1 800 480 25 7\n'
for i in range(280000,300000,100): round_(t+i)
print('pornit din nou:',len(log)-n); t+=100000; n=len(log); session(0)
for i in range(300000,310000,100): round_(t+i)
print('sesiune noua:',[(a-log[n][0],b['type']) for a,b in log[n:]]); left=[k for k,v in objs.items() if v[1]>0 and k not in(TRUE,FALSE)]; print('obiecte ramase',len(left),'fisiere inchise',closed[0])

# ---- the offer: the description of the cluster display, and the check of the stream's size
def call(f,*a):
    for i,v in enumerate(a): uc.reg_write(R[i],v)
    uc.reg_write(UC_ARM_REG_SP,STK+0xff00); uc.reg_write(UC_ARM_REG_LR,H+0xff00); uc.emu_start(B+f,H+0xff00); return r(0)
def make(x): return new({k:make(v) for k,v in x.items()} if isinstance(x,dict) else [make(v) for v in x] if isinstance(x,list) else x)
def show(k):
    o=objs[k][0]; return {a:show(b) for a,b in o.items()} if isinstance(o,dict) else [show(v) for v in o] if isinstance(o,list) else o
def f_seti():
    d=objs[r(0)][0]; k=objs[r(1)][0]; v=r(2)|r(3)<<32; d[k]=new(v); ret(0)
def f_geti():
    d=objs[r(0)][0]; k=objs[r(1)][0]; v=objs[d[k]][0]; uc.mem_write(r(2),b'\0\0\0\0'); uc.reg_write(R[1],v>>32); ret(v)
def f_count(): ret(len(objs[r(0)][0]))
def f_at(): ret(objs[r(0)][0][r(1)])
cf[7]=fn(9,f_seti); cf[8]=fn(10,f_geti); cf[9]=fn(11,f_count); cf[10]=fn(12,f_at); CF=M+0x9000; OFF=M+0x9100; uc.mem_write(CF,struct.pack('<22I',*cf)); uc.mem_write(OFF,struct.pack('<I',CF))
answer=[1]; F[B+0x7130]=lambda: ret(answer[0])
offer=bl_target(0x466c)
def panel(w,h,s): return {'widthPixels':w,'heightPixels':h,'widthPhysical':193,'heightPhysical':116,'maxFPS':25,'viewAreas':[{'originXPixels':0,'originYPixels':0,'widthPixels':w,'heightPixels':h,'safeArea':dict(zip(('originXPixels','originYPixels','widthPixels','heightPixels'),s))}]}
def offered(wish,rc=1):
    night[0]=wish; answer[0]=rc; i=make({'displays':[{'widthPixels':800},panel(800,480,(127,52,546,346))]}); before=show(i); assert call(offer,OFF,0,i)==rc; now_=show(i); assert now_['displays'][0]==before['displays'][0]; return now_['displays'][1],before['displays'][1]
for w in ('1 1840 1104 15 0\n','1 1600 960 20 3\n','0 1280 768 20 0\n','1 800 480 25 0\n'):
    a,b=offered(w); print(w.strip(),'->',repr(trace[0]),{k:v for k,v in a.items() if k!='viewAreas'},a['viewAreas'][0])
for w,rc in ((None,1),('',1),('1 1840',1),('1 1841 1104 15 0\n',1),('1 9999 480 15 0\n',1),('1 1840 1104 15 0\n',0)):
    a,b=offered(w,rc); assert a==b,(w,a)
print('fara dorinta sau cu una gresita: nimic schimbat')
def sps(path):
    d=open(path,'rb').read(4096); i=d.index(b'\0\0\1\x67')+3; j=d.index(b'\0\0\1',i); j-=d[j-1]==0; return d[i:j]
def check(n): uc.mem_write(M+0xa000,n); return struct.unpack('<i',struct.pack('<I',call(0x1e328,M+0xa000,len(n),M+0xb000,M+0xc000)))[0],struct.unpack('<4I',uc.mem_read(M+0xb000,16))
for f in sys.argv[2:]: n=sps(f); print(f.split('/')[-1],'nivel',n[3],'verificare',*check(n)); bad=bytearray(n); bad[1]=122; bad2=bytearray(n); bad2[3]=51; print('   profil 122:',check(bytes(bad))[0],' nivel 51:',check(bytes(bad2))[0])
