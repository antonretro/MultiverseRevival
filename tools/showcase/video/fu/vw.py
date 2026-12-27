import sys,numpy as np
from PIL import Image,ImageDraw
def view(f,key,o,x0,x1,rows,z=1,gain=1.,g=.6):
    a=np.load(f)[key][...,:3].astype(np.float32);a=255*(np.clip(a*gain/255,0,1))**g;h=a.shape[0];n=-(-(x1-x0)//rows);W=Image.new('RGB',(n*16*z,rows*(h*z+12)));d=ImageDraw.Draw(W)
    for k in range(rows):
        q=a[:,(x0+k*n)*16:(x0+k*n+n)*16].astype(np.uint8)
        if q.shape[1]:W.paste(Image.fromarray(q).resize((q.shape[1]*z,h*z),0),(0,k*(h*z+12)+12))
        for x in range(0,n,2):d.text((x*16*z,k*(h*z+12)),str(x0+k*n+x),fill='yellow')
    W.save(o)
if __name__=='__main__':view(sys.argv[1],sys.argv[2],sys.argv[3],int(sys.argv[4]),int(sys.argv[5]),int(sys.argv[6]))
