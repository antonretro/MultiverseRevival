import sys,re,json,urllib.request
def get(u):return urllib.request.urlopen(urllib.request.Request(u,headers={'User-Agent':'Mozilla/5.0','Accept-Language':'en-US','Cookie':'SOCS=CAI'}),timeout=20).read().decode('utf8','replace')
for v in sys.argv[1:]:
    h=get('https://www.youtube.com/watch?v='+v);m=re.search(r'ytInitialPlayerResponse\s*=\s*(\{.*?\});(?:var|</script>)',h,re.S)
    d=json.loads(m[1]) if m else {};x=d.get('videoDetails',{});print('##',v,x.get('title'),'|',x.get('author'),x.get('channelId'),x.get('lengthSeconds'));print((x.get('shortDescription') or '')[:900]);f=d.get('streamingData',{}).get('adaptiveFormats',[]);print(sorted({(q.get('qualityLabel'),q.get('bitrate')) for q in f if q.get('qualityLabel')},key=str)[:12])
