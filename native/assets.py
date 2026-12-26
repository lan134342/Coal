from PIL import Image, ImageDraw
import math,struct,os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
S=8
black=(0,0,0,255); white=(255,255,255,255)
def shape(kind):
    im=Image.new('RGBA',(32*S,32*S))
    d=ImageDraw.Draw(im)
    def line(points,w,c):
        d.line([(round(x*S),round(y*S)) for x,y in points],c,round(S*w),joint="curve")
        for x,y in points:
            d.ellipse(((x-w/2)*S,(y-w/2)*S,(x+w/2)*S,(y+w/2)*S),fill=c)
    for c,w in [(white,4.4),(black,2.1)]:
        def circle(x,y,r,fill=True):
            r=r+(w-2.1)/2
            d.ellipse(((x-r)*S,(y-r)*S,(x+r)*S,(y+r)*S),fill=c if fill else None,outline=c,width=int(w*S))
        if kind==13 and c==black: circle(16,16,1.1)
        if kind in [0,10,12]:
            circle(16,16,4)
            if kind==10:
                line([(22,7),(23,5),(26,5),(27,7),(25,10),(25,11)],w,c)
                circle(25,14.5,1.1)
            if kind==12:
                circle(24,8,5,False);line([(24,6),(24,8),(26,9)],w*.65,c)
        if kind==1:
            line([(16,6),(16,26)],w,c)
            for y,q in [(5,1),(27,-1)]:
                line([(11.8,y),(14.2,y),(16,y+1.6*q),(17.8,y),(20.2,y)],w,c)
        if kind==2:
            for a in range(4):
                line([(16+q*math.cos(a*math.pi/2),16+q*math.sin(a*math.pi/2)) for q in [4,11]],w,c)
            circle(16,16,1.3)
        if kind in [3,4,5,6,7,8]:
            angles={3:[0],4:[90],5:[45],6:[-45],7:[0,90],8:[-90]}[kind]
            for angle in angles:
                a=math.radians(angle)
                def p(x,y=0):
                    return (16+x*math.cos(a)-y*math.sin(a),16+x*math.sin(a)+y*math.cos(a))
                line([p(-11),p(11)],w,c)
                for q in ([1] if kind==8 else [-1,1]):
                    line([p(q*7,-4),p(q*11),p(q*7,4)],w,c)
        if kind==9:
            poly=[(13,16),(13,5),(14,4),(15,5),(15,13),(17,12),(19,13),(21,13),(24,15),(24,21),(22,26),(14,26),(7,17),(8,16),(10,16),(13,19)]
            d.polygon([(x*S,y*S) for x,y in poly],fill=c)
            line(poly+[poly[0]],w,c)
        if kind==11:
            circle(16,16,9,False);line([(10,10),(22,22)],w,c)
    return im.resize((32,32),Image.Resampling.LANCZOS)
rc=['#pragma code_page(65001)','1 ICON "coal.ico"']
strip=Image.new('RGB',(14*48,96),(244,243,240))
ImageDraw.Draw(strip).rectangle((0,48,624,96),fill=(32,32,32))
for i in range(14):
    im=shape(i)
    for y in [8,56]:strip.paste(im,(i*48+8,y),im)
    hot=(14,4) if i==9 else (16,5) if i==8 else (16,16)
    mask=bytes(128)
    data=struct.pack('<IiiHHIIiiII',40,32,64,1,32,0,4096,0,0,0,0)+im.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes('raw','BGRA')+mask
    filename=f'pointer{i}.cur'
    with open(filename,'wb') as file:
        file.write(struct.pack('<HHHBBBBHHII',0,2,1,32,32,0,0,*hot,len(data),22)+data)
    rc.append(f'{101+i} CURSOR "{filename}"')
strip.save('../render/cursors.png')
icon=Image.new('RGBA',(256,256));d=ImageDraw.Draw(icon)
for color,delta in [(white,8),(black,0)]:
    d.rounded_rectangle((24-delta,65-delta,232+delta,224+delta),radius=80,fill=color)
    for m in [-1,1]:
        d.polygon([(128+m*(96+delta),118),(128+m*(91+delta),24-delta),(128+m*(18-delta),85)],fill=color)
for x in [84,172]:
    d.ellipse((x-25,111,x+25,172),fill=(255,196,45),outline=None)
    d.ellipse((x-13,120,x+13,163),fill=black)
icon.save('coal.ico',sizes=[(16,16),(20,20),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
open('coal.rc','w',encoding='utf8').write('\n'.join(rc)+'\n')


