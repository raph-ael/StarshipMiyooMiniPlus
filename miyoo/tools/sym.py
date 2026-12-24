# sym.py <elf> <hex...>  turns addresses into function names
import subprocess,sys,bisect
t=[]
for l in subprocess.run(['nm','-C','--defined-only',sys.argv[1]],capture_output=True,text=True).stdout.splitlines():
    a,k,n=l.split(' ',2)
    if k in 'tTwW' and not n.startswith('$'): t.append((int(a,16)&~1,n))
t.sort(); ks=[a for a,_ in t]
for h in sys.argv[2:]:
    v=int(h,16); i=bisect.bisect(ks,v)-1; print(h,t[i][1][:110],'+%#x'%(v-t[i][0]))
