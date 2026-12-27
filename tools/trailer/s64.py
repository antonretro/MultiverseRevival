import clip;from clip import *
clip.D.insert(1,'C:/mvr_video/sm64_3d/root')
m=rd('C:/Users/Anthony/Downloads/SFMB-DEMO2.1/Resources/Map/Classic/1-1.sfmb_map')
K='20-75:R;76-400:RB;100-118:RBJ;215-240:RBJ;300-322:RBJ;372-400:RBJ'
a,b,s=map(int,sys.argv[1:4]);run('t64',dict(m,GameTheme='SM64'),K,a,b,{},s)
F=np.load(O+'t64.npy',mmap_mode='r')
if s>1:
    o=Image.new('RGB',(2*960,-(-len(F)//2)*554))
    for i,f in enumerate(F):o.paste(Image.fromarray(np.asarray(f)).resize((958,552)),(i%2*960,i//2*554))
    o.save(O+'t64.png')
