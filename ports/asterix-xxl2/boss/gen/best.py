import sys; sys.path.insert(0,__import__('os').path.dirname(__file__))
from ps2ok import *
IDX=[(b,opsp(b),len(pdis_(b))) for b in PCF if b<0x5ec000]
def best(a,n=4):
    q=ops2(a); x=set(k for k,_ in q); m_=len(flow(a)[0]); r=[]
    if not x: return []
    sq=[k for k,_ in q]
    for b,o,l in IDX:
        y=set(k for k,_ in o)
        if len(y)<1: continue
        j=len(x&y)/len(x|y)
        if j>.45:
            t=difflib.SequenceMatcher(None,sq,[k for k,_ in o],False).ratio(); z=min(l,m_)/max(l,m_); r.append((round(j+t+z*.5,2),hex(b),l,'П' if sigok(a,b) else '-'))
    r.sort(key=lambda t:-t[0]); return r[:n]
if __name__=='__main__':
    for q in sys.argv[1:]: a=int(q,16); print(hex(a),len(flow(a)[0]),best(a))
