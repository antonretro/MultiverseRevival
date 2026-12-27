"""the few picture functions trailer.py needs, on PIL and numpy"""
import numpy as np
from PIL import Image,ImageFilter,ImageDraw
INTER_NEAREST,INTER_LINEAR,INTER_AREA,LINE_AA=Image.NEAREST,Image.BILINEAR,Image.BOX,0
def resize(A,size,fx=None,fy=None,interpolation=Image.BILINEAR):
    size=size or (max(1,round(A.shape[1]*fx)),max(1,round(A.shape[0]*fy)));return np.asarray(Image.fromarray(np.ascontiguousarray(A)).resize(size,interpolation)).copy()
def GaussianBlur(A,k,s):return np.asarray(Image.fromarray(A).filter(ImageFilter.GaussianBlur(s))).copy()
def addWeighted(A,a,B,b,g):return np.clip(A.astype(np.float32)*a+B.astype(np.float32)*b+g,0,255).astype(np.uint8)
