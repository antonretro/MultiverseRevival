import sys;sys.path.insert(0,'.')
import cc;from cc import *;import cc_back
HA=[(11,6,14,11),(29,6,32,11),(46,4,51,9),(72,4,76,9),(79,4,83,9),(77,4,78,5),(102,4,107,7),(112,5,115,7),(135,4,137,9),(142,4,143,9),(138,4,141,5)]
HB=[(16,1,19,6),(24,1,27,6),(20,1,23,3),(16,7,17,9),(26,7,27,9)]
blk=W((20,8,23,8));br=W((122,8,124,8));big=W((115,5,117,6),(150,1,152,2))-{(150,3)};pipe=W((156,10,157,11))
clean(A,na,colA,5,13,coinA,blk|br|big|pipe,sA,lavA,semi=semA);a0=A.copy();cc_back.paint(A,HA)
def two(M,N,x0,x1):
    f=lambda q:np.clip(q[:240,x0:x1]*1.2,0,255).astype(np.uint8);return Image.fromarray(np.concatenate([f(M),f(N)])).resize(((x1-x0)*2,960),0)
two(a0,A,130,850).save('../px/c1.png');two(a0,A,1100,1820).save('../px/c2.png')
