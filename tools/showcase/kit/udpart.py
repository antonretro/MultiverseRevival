"""udpart.py <x> <feet row> <out> [hearts]: the long crypt by itself with Mario starting at x,row, to try a part of it"""
import sys;sys.path[:0]=['C:/mvr_video/work/kit']
from ud import *
x,y=float(sys.argv[1]),int(sys.argv[2]);themes();b=lower();b.name=None;b.kw['InitialHP']=int(sys.argv[4]) if len(sys.argv)>4 else 2
b.mapobj(1003,int(x),y-1);write('part','t',[b],[(x*16,(y-1)*16)],time=900,out=sys.argv[3])
