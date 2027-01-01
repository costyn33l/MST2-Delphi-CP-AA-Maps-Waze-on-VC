import struct,sys
from unicorn import *; from unicorn.arm_const import *
f=open(sys.argv[1],'rb').read(); B=0x40000000; uc=Uc(UC_ARCH_ARM,UC_MODE_ARM)
phoff,=struct.unpack_from('<I',f,28)
phn,=struct.unpack_from('<H',f,44)
ph=[struct.unpack_from('<8I',f,phoff+32*i) for i in range(phn)]
uc.mem_map(B,0x12e000)
for t,o,v,_,fs,ms,fl,al in ph:
    if t==1:
        pg=o&~0xfff; vb=v&~0xfff; n=(o+fs-pg); uc.mem_write(B+vb,f[pg:pg+((n+0xfff)&~0xfff)][:0x12e000-vb])   # as the loader maps whole pages of the file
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
night=['1 1840 1104 15 0 0\n']; now=[0]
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
wheel_files = {}
def p_open():
    n=cs(r(0))
    if n=='/dev/shmem/aanav.offer': assert r(1)==0x301 and r(2)==0o666; ret(10); return
    if n in wheel_files: ret(wheel_files[n][0]); return
    if n=='/dev/shmem/aanav.pic': ret(-1); return
    assert n=='/dev/shmem/aanav.view'; ret(9 if night[0] is not None else -1)
def p_write(): assert r(0)==10; trace[0]=bytes(uc.mem_read(r(1),r(2))).decode(); ret(r(2))
def p_read():
    for fd, data in wheel_files.values():
        if r(0)==fd:
            data=data[:r(2)]
            uc.mem_write(r(1),data)
            ret(len(data))
            return
    assert r(0)==9 and r(2)>=len(night[0]); uc.mem_write(r(1),night[0].encode()); ret(len(night[0]))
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
night[0]='1 1840 1104 15 1 0\n'
for i in range(70000,75000,100): round_(t+i)
print('kick:',[(a-log[n][0],b['params']['nightMode'],b['params']['displayUUID'][:8]) for a,b in log[n:]]); n=len(log); night[0]='0 1840 1104 15 1 0\n'
for i in range(75000,200000,100): round_(t+i)
print('oprit din meniu: comenzi noi',len(log)-n); night[0]=None
for i in range(200000,280000,100): round_(t+i)
print('fara fisier: comenzi noi',len(log)-n); night[0]='1 800 480 25 7 0\n'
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
for w in ('1 1840 1104 15 0 0\n','1 1600 960 20 3 0\n','0 1280 768 20 0 0\n','1 800 480 25 0 0\n'):
    a,b=offered(w); print(w.strip(),'->',repr(trace[0]),{k:v for k,v in a.items() if k!='viewAreas'},a['viewAreas'][0])
for w,rc in ((None,1),('',1),('1 1840',1),('1 1841 1104 15 0 0\n',1),('1 9999 480 15 0 0\n',1),('1 1840 1104 15 0 0\n',0)):
    a,b=offered(w,rc); assert a==b,(w,a)
print('fara dorinta sau cu una gresita: nimic schimbat')
def sps(path):
    d=open(path,'rb').read(4096); i=d.index(b'\0\0\1\x67')+3; j=d.index(b'\0\0\1',i); j-=d[j-1]==0; return d[i:j]
def check(n): uc.mem_write(M+0xa000,n); return struct.unpack('<i',struct.pack('<I',call(0x1e328,M+0xa000,len(n),M+0xb000,M+0xc000)))[0],struct.unpack('<4I',uc.mem_read(M+0xb000,16))
for f in sys.argv[2:]: n=sps(f); print(f.split('/')[-1],'nivel',n[3],'verificare',*check(n)); bad=bytearray(n); bad[1]=122; bad2=bytearray(n); bad2[3]=51; print('   profil 122:',check(bytes(bad))[0],' nivel 51:',check(bytes(bad2))[0])

# ---- showUI again: only when the number changes within a session, also with the app's own colours
log.clear(); session(0); t+=500000; night[0]='1 800 480 25 7 3\n'
for i in range(0,10000,100): round_(t+i)
assert [b['type'] for a,b in log].count('showUI')==1; n=len(log); night[0]='1 800 480 25 7 4\n'
for i in range(10000,12000,100): round_(t+i)
new_=[b for a,b in log[n:] if b['type']=='showUI']; assert len(new_)==1 and new_[0]==[b for a,b in log if b['type']=='showUI'][0],new_
log.clear(); night[0]='0 800 480 25 7 5\n'
for i in range(12000,20000,100): round_(t+i)
assert [b['type'] for a,b in log]==['showUI'],log; print('showUI din nou: o data la fiecare schimbare, si fara culori de noapte')

if phn == 4:
    # Drive the real session worker, command builder and pinned send_command.
    uc.mem_write(B+REC+60,struct.pack('<22I',*cf))
    log.clear()
    def wheel(at, generation, put, up, down, marker=' '):
        header = [0]*28
        header[0],header[1],header[10],header[14],header[27] = 0x50564e41,2,1,put,generation
        wheel_files['/dev/shmem/aanav.pic'] = (11,struct.pack('<28I',*header))
        wheel_files['/dev/shmem/aanav.zoom'] = (12,('%08d%s%08d\n'%(up,marker,down)).encode())
        round_(t+20000+at)
    wheel(0,1,10,5,0)
    wheel(100,1,11,5,0)
    wheel(200,1,12,6,0)
    wheel(450,1,13,6,1,'-')
    wheel(550,0,14,6,1,'-')
    wheel(650,2,15,6,1,'-')
    wheel(750,2,16,6,1,'-')
    wheel(1050,2,17,6,1,'-')  # A stale marker cannot restart the hold.
    assert [cmd for _,cmd in log] == [
        {'type':'changeMapZoomLevel', 'params':{'uuid':'bc992b19-a90b-4144-948f-080298f37865','zoomDirection':d}}
        for d in (0,1)], log
    wheel_files.clear()
    print('Wheel zoom: cluster in/out, no replay after map loss or reconnect')

uc.reg_write(UC_ARM_REG_C1_C0_2,uc.reg_read(UC_ARM_REG_C1_C0_2)|0xf<<20); uc.reg_write(UC_ARM_REG_FPEXC,0x40000000)
# ---- receiving: the same packets as the library itself delivers; a picture that is too large becomes an empty one
import random
RX=M+0xe000-0x2000; BODY=0x54000000; uc.mem_map(BODY,0x80000); PK=M+0xb800; ERR=M+0xb900; CAP=250000
CI=M+0xba00; src=[b'',0]; crypt=[]; skipfile=[]
def p_errno(): ret(ERR)
def p_update():
    a=r(1); k=r(2); assert r(3)==a and r(0)==CI; crypt.append(bytes(uc.mem_read(a,k))); ret(0)
def p_read2():
    if r(0)==9: return p_read()
    assert r(0)==5; k=min(r(2),len(src[0]),random.choice((1,7,1460,65536))); assert r(2)>0
    if not src[0]:
        if src[1]: ret(0)
        else: uc.mem_write(ERR,struct.pack('<I',11)); ret(-1)
        return
    if random.random()<.1: uc.mem_write(ERR,struct.pack('<I',random.choice((4,11)))); ret(-1); return
    uc.mem_write(r(1),src[0][:k]); src[0]=src[0][k:]; ret(k)
def p_open2():
    n=cs(r(0))
    if n=='/dev/shmem/aanav.skipped': assert r(1)==0x301 and r(2)==0o666; ret(11); return
    p_open()
def p_write2():
    if r(0)==11: skipfile.append(bytes(uc.mem_read(r(1),r(2))).decode()); ret(r(2)); return
    p_write()
UP=fn(20,p_update); F[B+0x3694]=p_read2; F[B+0x3640]=p_errno; F[B+0x3994]=p_open2; F[B+0x3568]=p_write2
def p_parse():     # cp111_packet_parse_header, cp111_packet_finish: the real ones, reached through the table
    uc.reg_write(UC_ARM_REG_PC,B+0xb668)
def p_finish(): uc.reg_write(UC_ARM_REG_PC,B+0xb6c4)
F[B+0x32e0]=p_parse; F[B+0x3898]=p_finish
def attach(gen):
    uc.mem_write(RX,struct.pack('<8I',CI,BODY,CAP,0,0,0,5,gen)+b'\0'*200); uc.mem_write(CI+71*4,struct.pack('<I',UP))
def packet(op,body,ts=0x1122334455667788): return struct.pack('<IB3xQ',len(body),op,ts)+b'\0'*112+body
def pull(f,gen):
    got=[]
    for _ in range(400000):
        rc=call(f,RX,gen,PK); rc-=(rc>>31)<<32
        if rc==0:
            if not src[0] and not src[1]: return got
            continue
        if rc!=1: got.append(rc); return got
        op,size,ts=struct.unpack('<IIQ',uc.mem_read(PK,16)); got.append((op,size,bytes(uc.mem_read(BODY,size))))
night_rx=bl_target(0x1b9e0); STOCK=0x1cda0; F[B+0x38c8]=lambda: uc.reg_write(UC_ARM_REG_PC,B+STOCK); random.seed(5)
for turn in range(6):
    pk=[(random.choice((0,0,0,1,2)),random.randbytes(random.choice((1,15,16,17,900,40000,249999,250000)))) for _ in range(12)]+[(4,b'')]
    res=[]
    for f in (STOCK,night_rx):
        attach(7+turn); crypt.clear(); src[:]=[b''.join(packet(*x) for x in pk),1]; res.append((pull(f,7+turn),list(crypt)))
    assert res[0]==res[1] and res[0][0]==[(a,len(b),b) for a,b in pk]+[2],turn
print('primire: aceleasi pachete ca biblioteca originala, la fel si sfarsitul fluxului')
for big in (250001,262144,600011,1000000):
    a,b,c=random.randbytes(5000),random.randbytes(big),random.randbytes(30)
    attach(20); crypt.clear(); src[:]=[packet(1,b'cfg')+packet(0,a)+packet(0,b)+packet(0,c),1]; g=pull(night_rx,20)
    assert g==[(1,3,b'cfg'),(0,5000,a),(0,0,b''),(0,30,c),2],[x[:2] if isinstance(x,tuple) else x for x in g]
    assert b''.join(crypt)==a+b+c and all(len(x)%16==0 for x in crypt[1:-2]) and [int(x,16) for x in skipfile[-1].split()][1:]==[1,big]
    attach(21); src[:]=[packet(0,b),1]; assert pull(STOCK,21)==[-7]
attach(22); src[:]=[packet(0,b'x'*4000001)[:5000],0]; assert pull(night_rx,22)==[-7]
attach(23); src[:]=[packet(0,b'y'*300000)[:100000],1]; g=pull(night_rx,23); assert g==[-6],g        # ended in the middle of the large one
attach(24); src[:]=[packet(0,b'z'*10),1]; assert pull(night_rx,24)==[(0,10,b'z'*10),2]                # and nothing of it is left for the next stream
attach(25); src[:]=[packet(0,b'y'*300000)[:100000],0]; pull(night_rx,25); attach(26); src[:]=[packet(0,b'q'*10),1]; assert pull(night_rx,26)==[(0,10,b'q'*10),2]
print('imagine prea mare: sarita, cifrul ramane in pas, fluxul continua (biblioteca originala il inchide cu -7)')

# ---- the check of the picture
feed=bl_target(0x1ba94); G=M+0xd800; want=[0]; seen=[]
def p_feed():
    sp=uc.reg_read(UC_ARM_REG_SP); seen.append(tuple(r(i) for i in range(4))+struct.unpack('<10I',uc.mem_read(sp,40))[:1]+struct.unpack('<8I',uc.mem_read(sp+8,32))[:7]); uc.mem_write(struct.unpack('<I',uc.mem_read(sp+32,4))[0],struct.pack('<I',77)); ret(want[0])
F[B+0x355c]=p_feed; WR=M+0xd700
def feed_(rc,size):
    want[0]=rc; uc.mem_write(G,struct.pack('<3I',39,4,1)); sp=STK+0xf000; uc.mem_write(sp,struct.pack('<IIQQIII',size,0,0x1122334455,0x66778899aa,0xabc0,281000,WR))
    for i,v in enumerate((G,9,0,BODY)): uc.reg_write(R[i],v)
    uc.reg_write(UC_ARM_REG_SP,sp); uc.reg_write(UC_ARM_REG_LR,H+0xff00); uc.emu_start(B+feed,H+0xff00); assert uc.reg_read(UC_ARM_REG_SP)==sp
    v=r(0); return v-((v>>31)<<32),struct.unpack('<3I',uc.mem_read(G,12))[2],struct.unpack('<I',uc.mem_read(WR,4))[0]
for rc in (0,1,2,-10,-14,-20): assert feed_(rc,500)==(rc,1,77),rc
assert seen[-1]==(G,9,0,BODY,500,0x22334455,0x11,0x778899aa,0x66,0xabc0,281000,WR),[hex(x) for x in seen[-1]]
k=len(skipfile)
for rc in (-11,-12,-13): assert feed_(rc,500)==(0,0,0),rc
assert len(skipfile)==k+3 and [int(x,16) for x in skipfile[-1].split()][1:]==[13,500]; assert feed_(-11,0)==(0,0,0) and len(skipfile)==k+3
print('imagine stricata: sarita, se asteapta urmatoarea imagine completa; configuratie gresita: ca inainte')
