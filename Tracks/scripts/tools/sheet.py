import sys
from PIL import Image, ImageDraw, ImageFont
d=sys.argv[1]; out=sys.argv[2]
def font(sz, bold=False):
    for p in ['/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf' if bold else '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',
              '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf' if bold else '/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf']:
        try: return ImageFont.truetype(p, sz)
        except Exception: pass
    return ImageFont.load_default()
items=[('bass.png','BITTERN','bass synth  ·  neon purple'),('wood.png','WOODPECKER','stutter effect  ·  forest green, grains'),
       ('wt.png','KIWIBIRD','wavetable synth'),('hyb.png','MOCKINGBIRD','two sounds morphed into one'),('skweepy.png','SKWEEPY CHEEP','the original  ·  night sky')]
ims=[(Image.open(f'{d}/{f}').convert('RGB'),n,t) for f,n,t in items]
colw=1280; pad=36; lab=74
W=pad*3+colw*2
def fit(im,w):
    if im.width==w: return im
    return im.resize((w, round(im.height*w/im.width)), Image.LANCZOS)
rows=[(ims[0],ims[1]),(ims[2],ims[3])]
y=pad+70
place=[]
for a,b in rows:
    ia,ib=fit(a[0],colw),fit(b[0],colw)
    h=max(ia.height,ib.height)
    place.append((ia,a[1],a[2],pad,y)); place.append((ib,b[1],b[2],pad*2+colw,y))
    y+=lab+h+pad
last=ims[4]; il=last[0]
place.append((il,last[1],last[2],(W-il.width)//2,y)); y+=lab+il.height+pad
sheet=Image.new('RGB',(W,y),(5,5,8)); dr=ImageDraw.Draw(sheet)
dr.text((pad,pad-6),'SKWEEPY  ·  ALL FIVE PLUG-INS  ·  NIGHT LOOK',fill=(170,170,185),font=font(34,True))
for im,n,t,x,yy in place:
    dr.text((x+4,yy+12),n,fill=(245,245,250),font=font(34,True))
    w=dr.textlength(n,font=font(34,True))
    dr.text((x+4+w+22,yy+22),t,fill=(150,150,165),font=font(24))
    sheet.paste(im,(x,yy+lab))
sheet.save(out); print(sheet.size)
