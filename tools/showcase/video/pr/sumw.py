import pickle,sys,collections
for n in sys.argv[1:]:
    R=pickle.load(open(f'who_{n}.pkl','rb'));tr=[]
    for i,k,fl,x,y,e in R:
        g=26 if k in('rex','bare') else 40 if k in('open','shut') else 7;kk={'shut':'open'}.get(k,k)
        for q in tr:
            if q['n']==kk and abs(q['x'][-1]-x)<g and abs(q['y'][-1]-y)<(g if kk!='open' else 60) and (kk!='open' or abs(q['x'][-1]-x)<8):q['i'].append(i);q['x'].append(x);q['y'].append(y);break
        else:tr.append(dict(n=kk,i=[i],x=[x],y=[y]))
    o=collections.defaultdict(list)
    for q in tr:
        if len(q['i'])>1:o[q['n']].append(f"({min(q['x'])/16:.1f}{'..%.1f'%(max(q['x'])/16) if max(q['x'])-min(q['x'])>3 else ''},{min(q['y'])/16:.1f}{'..%.1f'%(max(q['y'])/16) if max(q['y'])-min(q['y'])>3 else ''})x{len(q['i'])}")
    print('##',n)
    for k,v in o.items():print(k,' '.join(v))
