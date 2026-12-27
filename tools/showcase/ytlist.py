import sys,re,json,urllib.request,urllib.parse
def get(u):return urllib.request.urlopen(urllib.request.Request(u,headers={'User-Agent':'Mozilla/5.0','Accept-Language':'en-US','Cookie':'SOCS=CAI'}),timeout=20).read().decode('utf8','replace')
def walk(o,out):
    if isinstance(o,dict):
        if 'videoRenderer' in o:
            v=o['videoRenderer'];t=lambda k:''.join(r.get('text','') for r in v.get(k,{}).get('runs',[])) or v.get(k,{}).get('simpleText','');out.append((v.get('videoId'),t('title'),t('ownerText') or t('longBylineText'),t('lengthText'),t('publishedTimeText'),t('viewCountText')))
        if 'lockupViewModel' in o:
            v=o['lockupViewModel'];m=v.get('metadata',{}).get('lockupMetadataViewModel',{});out.append((v.get('contentId'),m.get('title',{}).get('content'),'','','',''))
        for x in o.values():walk(x,out)
    elif isinstance(o,list):
        for x in o:walk(x,out)
for q in sys.argv[1:]:
    h=get(q if q.startswith('http') else 'https://www.youtube.com/results?search_query='+urllib.parse.quote(q));m=re.search(r'ytInitialData\s*=\s*(\{.*?\});</script>',h,re.S);L=[]
    if m:walk(json.loads(m[1]),L)
    print('##',q,len(L));seen=set()
    for r in L[:30]:
        if r[0] not in seen:seen.add(r[0]);print('  ',' | '.join(str(x) for x in r))
