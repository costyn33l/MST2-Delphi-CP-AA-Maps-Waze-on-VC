#!/usr/bin/env python3
"""runHMI.sh with NavIgnore, written as changes to the unit's own runHMI.sh: mkdelta.py <factory file> <changed file> <hmi_delta.h>
Only the added bytes are kept, nothing of the factory file."""
import difflib,sys
a,b=(open(p,'rb').read() for p in sys.argv[1:3]); ops=[]; text=b''
for op,i,j,k,l in difflib.SequenceMatcher(None,a,b,autojunk=False).get_opcodes():
    if op=='equal': ops.append((i,j-i))
    elif op!='delete': ops.append((-1-len(text),l-k)); text+=b[k:l]
out=b''.join(a[x:x+n] if x>=0 else text[-1-x:-1-x+n] for x,n in ops); assert out==b
with open(sys.argv[3],'w') as f:
    f.write('/* made by unit/mkdelta.py: {from, length}; from < 0 = added text at -1 - from */\nstatic const short hmi_delta[][2] = {\n')
    for i in range(0,len(ops),10): f.write('    '+' '.join('{%d, %d},'%o for o in ops[i:i+10])+'\n')
    f.write('};\nstatic const char hmi_added[] = {'+', '.join(str(c if c<128 else c-256) for c in text)+'};    /* '+text[:-4].decode()+' and four bytes that keep the CRC32 */\n')
print(len(ops),'parts,',len(text),'bytes added')
