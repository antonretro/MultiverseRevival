from PIL import Image
W=Image.new('RGB',(1560,1040),(90,40,120))
for k,n in enumerate(__import__('sys').argv[1:]):
    T=Image.open(f'C:/mvr_video/out/SMW/Sprite/Tile{n}.png').resize((512,512),0);W.paste(T,(k%3*520,k//3*520),T)
W.save('C:/mvr_video/yt/z1.png')
