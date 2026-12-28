"""cmpt.py <joined trace file> <first line there> <solo trace file>: where two games of one area part (positions and forms)"""
import sys,re
P=lambda f:[l.split() for l in open(f,errors='replace') if l.startswith('  at')]
a=P(sys.argv[1])[int(sys.argv[2])-1:];b=P(sys.argv[3]);f=lambda q:(q[1],q[2],q[3]);n=min(len(a),len(b))
s=min(range(-14,15),key=lambda s:sum(f(a[i])!=f(b[i+s]) for i in range(20,min(n-20,400))))
k=next((i for i in range(20,n-20) if f(a[i])!=f(b[i+s])),None);print('shift',s,'parts at',k)
if k:
    for i in(k-1,k,k+1,k+10):print(' '.join(a[i][1:]),'   |   ',' '.join(b[i+s][1:]))
print('start',' '.join(a[0][1:]),' | ',' '.join(b[0][1:]))
