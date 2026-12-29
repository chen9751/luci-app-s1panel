"""Build RGB565 icons, Nunito masks and reference images without networking."""
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
import hashlib, struct, json

root = Path(__file__).resolve().parents[1]
out = root/'tests'/'preview'
out.mkdir(exist_ok=True, parents=True)
build = root/'build'
build.mkdir(exist_ok=True)
atlas = Image.open(root/'assets/atlas.png').convert('RGB')
icons = {}
for i,path in enumerate(sorted((root/'assets/icons').glob('*.svg'),key=lambda p:p.stem)):
    x,y = i%5*512,i//5*512
    im = atlas.crop((x,y,x+512,y+512))
    assert im.getbbox()
    icons[path.stem] = im
assert len(icons)==20
storm = icons['thunderstorms'].copy()
hail = icons['hail']
for x,y,dx,dy in [(200,362,-32,35),(256,452,32,0),(312,392,10,5)]:
    # Keep only the blue pellets, excluding the cloud below the first one.
    for u in range(x-14,x+15):
        for v in range(y-14,y+15):
            r,g,b = hail.getpixel((u,v))
            if b-r>45:
                storm.putpixel((u+dx,v+dy),(r,g,b))
icons['storm-hail'] = storm

def pack(rgb):
    r,g,b = rgb
    return (r>>3)<<11 | (g>>2)<<5 | (b>>3)

def unpack(v):
    return ((v>>11)*255//31, (v>>5&63)*255//63, (v&31)*255//31)

def tune(rgb,name):
    r,g,b = rgb
    if b>r*2 and b>g*1.6:
        return (max(r,b//5),max(g,int(b*.72)),min(255,int(b*1.18)))
    if name in ('overcast-day','overcast-night','overcast') and r>185 and b>=r:
        return (r*3//4,g*4//5,b*7//8)
    return rgb

data = []
def emit(kind,name,values):
    lines = [','.join(map(str,values[i:i+32])) for i in range(0,len(values),32)]
    data.append('static const '+kind+' '+name+'[] = {\n'+',\n'.join(lines)+'\n};\n')

icon_table = ['{0,0,NULL}']
sheet = Image.new('RGB',(850,800))
for i,(name,im) in enumerate(icons.items()):
    im = im.crop(im.getbbox())
    size = {'clear-day':144,'clear-night':130}.get(name,150)
    im.thumbnail((size,size),Image.Resampling.LANCZOS)
    pixels = [pack(tune(p,name)) for p in im.getdata()]
    emit('uint16_t','icon'+str(i),pixels)
    icon_table.append('{%d,%d,icon%d}'%(im.width,im.height,i))
    im.putdata(list(map(unpack,pixels)))
    icons[name] = im
    sheet.paste(im,(i%5*170+(170-im.width)//2,i//5*160+(160-im.height)//2))
sheet.save(out/'icons.png')
data.append('static const struct icon icons[] = {'+','.join(icon_table)+'};\n')
mapping = json.loads((root/'assets/weather.json').read_text())
lookup = [[0,0] for _ in range(100)]
for k,pair in mapping.items():
    lookup[int(k)] = [list(icons).index(n)+1 for n in pair]
data.append('static const uint8_t weather[100][2] = {'+','.join('{%d,%d}'%tuple(row) for row in lookup)+'};\n')

chars = '0123456789\u2212\u00b0'
fonts = []
for idx,size in enumerate((136,104,74)):
    font = ImageFont.truetype(str(root/'assets/Nunito.ttf'),size,layout_engine=ImageFont.Layout.BASIC)
    font.set_variation_by_axes([800])
    glyphs = {}
    for j,c in enumerate(chars):
        mask = Image.new('L',(180,200))
        ImageDraw.Draw(mask).text((12,150),c,255,font=font,anchor='ls')
        box = mask.getbbox()
        mask = mask.crop(box)
        if j>=10:
            h = mask.height
            mask = mask.resize((round(mask.width*.78), round(h*.78) if j==11 else h),Image.Resampling.LANCZOS)
        glyphs[c] = (mask,round(-size*.35-mask.height/2) if j==10 else box[1]-150)
        key = 'g%d_%d'%(idx,j)
        emit('uint8_t',key,list(mask.getdata()))
        data.append('/* %s: left %d, top %d, advance %d */\n'%(key,box[0]-12,box[1]-150,round(font.getlength(c))))
    fonts.append(glyphs)
data.append('static const struct glyph fonts[3][12] = {\n')
for idx,glyphs in enumerate(fonts):
    data.append('{'+','.join('{%d,%d,%d,g%d_%d}'%(m.width,m.height,t,idx,j) for j,(m,t) in enumerate(glyphs.values()))+'},\n')
data.append('};\n')
(build/'assets.inc').write_text(''.join(data),encoding='ascii',newline='\n')

def resize(src,w,h,alpha=False):
    def mix(a,b,f):
        return (a*(256-f)+b*f+128)>>8
    def sample(a,b,c,d,u,v):
        return mix(mix(a,b,u),mix(c,d,u),v)
    pixels=list(src.getdata()) if alpha else list(map(pack,src.getdata()))
    sw,sh=src.size
    dest=Image.new('RGB',(w,h))
    out=[]
    for j in range(h):
        y,v=divmod(j*(sh-1)*256//(h-1),256)
        for i in range(w):
            x,u=divmod(i*(sw-1)*256//(w-1),256)
            a,b,c,d=[pixels[yy*sw+xx] for yy in (y,min(y+1,sh-1)) for xx in (x,min(x+1,sw-1))]
            if alpha:
                px=pack((sample(a,b,c,d,u,v),)*3)
            else:
                px=sum(sample(*[(k>>shift)&mask for k in (a,b,c,d)],u,v)<<shift
                       for shift,mask in ((11,31),(5,63),(0,31)))
            out.append(unpack(px))
    dest.putdata(out)
    return dest

def scale(n,pct):
    return (n*pct+50)//100

def layout(s):
    for pct in range(80,29,-1):
        group=[]
        for c in s:
            m,t=fonts[0][c]
            k=scale(pct,70) if c=='°' else pct
            group.append((m,scale(m.width,k),scale(m.height,k),scale(98+t,pct)))
        w=sum(g[1] for g in group)+4*(len(group)-1)
        if w<=158:
            return group,min(164-w,(170-w)//2+2),224-pct//2
    raise ValueError(s)

def frame(code,day,value):
    screen=Image.new('RGB',(170,320))
    if value is not None and str(code) in mapping:
        im=icons[mapping[str(code)][day]]
        pct=(95 if day else 99) if code==0 else 88 if code==3 else 90
        w,h=scale(im.width,pct),scale(im.height,pct)
        y=min(156-h,(160-h)//2+16-(4 if code>=51 else 0))
        screen.paste(resize(im,w,h),((170-w)//2,y))
    s=('--' if value is None else str(value)).replace('-','−')+'°'
    group,x,y=layout(s)
    for m,w,h,dy in group:
        screen.paste(resize(m,w,h,True),(x,y+dy))
        x+=w+4
    return screen

cases = [('sun',0,1,26),('moon',0,0,-5),('cloud',1,1,18),('rain',63,1,8),
         ('storm',95,1,28),('snow',73,0,-18),('overcast',3,1,17),('shower',80,0,-8),
         ('hail',96,1,-88),('missing',0,0,None)]
overview = Image.new('RGB',(5*182+12,2*332+12),'#252a32')
checks = []
for i,(name,code,day,value) in enumerate(cases):
    screen = frame(code,day,value)
    screen.save(out/(name+'.png'))
    overview.paste(screen,(12+i%5*182,12+i//5*332))
    raw = struct.pack('<54400H',*map(pack,screen.getdata()))
    assert len(raw)==108800
    checks.append('%d %d %d %s'%(code,day,127 if value is None else value,hashlib.sha256(raw).hexdigest()))
overview.save(out/'overview.png')
(build/'checks.txt').write_text('\n'.join(checks)+'\n')
for n in range(-99,100):
    layout(str(n).replace('-','\u2212')+'\u00b0')
print('199 temperatures checked, %d weather codes, 10 frames'%len(mapping))
