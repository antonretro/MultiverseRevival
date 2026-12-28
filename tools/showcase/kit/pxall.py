import sys;sys.path.insert(0,'C:/mvr_video/work/kit')
import importlib,numpy as np
from PIL import Image
n=sys.argv[1];m=importlib.import_module(n)
for k,v in vars(m).items():
    if isinstance(v,np.ndarray) and v.ndim==3 and v.shape[2]==3 and v.shape[0]>=224 and v.shape[1]>=400 and v.dtype==np.float32:
        np.save(f'C:/mvr_video/work/px/{n}_{k}.npy',v);W=v.shape[1];R=-(-W//1664);H=v.shape[0];o=Image.new('RGB',(1664,R*(H+4)))
        for r in range(R):o.paste(Image.fromarray(np.clip(v[:,r*1664:(r+1)*1664],0,255).astype(np.uint8)),(0,r*(H+4)))
        o.save(f'C:/mvr_video/work/px/{n}_{k}.png');print(n,k,v.shape)
