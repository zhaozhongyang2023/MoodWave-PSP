"""Make neutral, redistributable placeholders. No private artwork or Hub required."""
import io
from functools import lru_cache
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import numpy as np

@lru_cache(maxsize=32)
def font(size,bold):
    weight='Bold' if bold else 'Regular'
    return ImageFont.truetype('/usr/share/fonts/opentype/noto/NotoSansCJK-'+weight+'.ttc',size,index=2)

def encode(image):
    output=io.BytesIO()
    image.save(output,'JPEG',quality=94)
    return output.getvalue()

def asset(name,size):
    art=Image.new('RGBA',size)
    if name=='moodwave-logo':
        ImageDraw.Draw(art).ellipse((2,2,size[0]-3,size[1]-3),outline='#42d8b2',width=2)
    return art

def record():
    disc=Image.new('RGB',(144,144),'#101b21')
    draw=ImageDraw.Draw(disc)
    for i in range(2,53,3):
        draw.ellipse((i,i,143-i,143-i),outline='#334049')
    draw.ellipse((50,50,94,94),fill='#42d8b2')
    return disc

def vinyl(img,*args,**kwargs):
    img.paste(record().resize((88,88)),(13,86))

def text(image,x,y,value,size,color='#edf6f5',bold=False):
    ImageDraw.Draw(image).text((x,y),value,font=font(size,bold),fill=color,anchor='lm')

def background():
    image=Image.new('RGB',(480,272),'#151e24')
    logo=asset('moodwave-logo',(26,23))
    image.paste(logo,(15,10),logo)
    text(image,48,21,'MoodWave PSP',16,bold=True)
    ImageDraw.Draw(image).line((16,43,465,43),fill='#324449')
    return image

img=Image.new('RGB',(144,80),'#151e24')
logo=asset('moodwave-logo',(77,68))
img.paste(logo,(33,6),logo)
img.save('ICON0.PNG')
for local in [True,False]:
    img=background()
    for name in ['companion_corner_bg','companion_idle']:
        art=asset(name,(200,200))
        img.paste(art,(280,49),art if name=='companion_idle' else
                  Image.linear_gradient('L').rotate(90).resize(art.size).point(lambda v:min(218,v*3)))
    text(img,20,76,'记忆棒音乐' if local else '选择无线网络',18,'#73e5c5',True)
    text(img,20,199,'← 上一首     ○ 播放 / 暂停     → 下一首' if local else '↑ ↓ 选择网络     ○ 连接',13)
    text(img,20,230,'× 返回' if local else '△ 记忆棒音乐',13,'#afc1c5')
    Path('local.jpg' if local else 'wifi.jpg').write_bytes(encode(img))

# The PSP adds the input, five candidates and focus borders at runtime.
for mode,rows in enumerate([('QWERTYUIOP','ASDFGHJKL','ZXCVBNM'),
                            ('QWERTYUIOP','ASDFGHJKL','ZXCVBNM'),
                            ('1234567890','-&.空','')]):
    img=Image.new('RGB',(480,272),'#151e24')
    draw=ImageDraw.Draw(img)
    mint='#42d8b2'
    draw.ellipse((16,11,28,23),outline=mint,width=2)
    draw.line((26,22,32,28),fill=mint,width=2)
    text(img,41,19,'寻歌',14,bold=True)
    text(img,394,19,['中文拼音','英文','数字符号'][mode],12,mint)
    draw.rounded_rectangle((14,37,466,68),7,'#203139')
    draw.line((85,79,85,99),fill='#43585d')
    for j,letters in enumerate(rows):
        for i,c in enumerate(letters):
            x=240+int((i-(len(letters)-1)/2)*45)
            y=127+j*31
            draw.rounded_rectangle((x-20,y-13,x+20,y+13),5,'#23343d')
            draw.text((x,y),c,font=font(14,False),fill='white',anchor='mm')
    text(img,25,222,'L / R 选字       △ 确认汉字       □ 删除       SELECT 中英 / 数字',12,mint)
    draw.line((14,240,466,240),fill='#2a3b42')
    text(img,64,256,'○ 输入字母          START 搜索并播放          × 返回',12)
    Path(['keys.jpg','english.jpg','digits.jpg'][mode]).write_bytes(encode(img))

# Fixed pivot at (34,7). Store a small RGBA strip for native compositing.
import math
with open('arm.bin','wb') as out:
    for i in range(49):
        canvas=Image.new('RGBA',(44*4,74*4))
        pen=ImageDraw.Draw(canvas)
        angle=.42*i/48
        def point(x,y):
            return (round(4*(34+x*math.cos(angle)-y*math.sin(angle))),
                    round(4*(7+x*math.sin(angle)+y*math.cos(angle))))
        path=[point(0,0),point(0,48),point(-4,58)]
        pen.line(path,fill='#516269',width=13,joint='curve')
        pen.line(path,fill='#d8e5e6',width=8,joint='curve')
        pen.line([point(-3,55),point(-5,61)],fill='white',width=17)
        for r,col in [(18,'#687d85'),(14,'white'),(6,'#768b91')]:
            pen.ellipse((136-r,28-r,136+r,28+r),fill=col)
        out.write(canvas.resize((44,74),Image.Resampling.LANCZOS).tobytes())

# Fixed-width alpha masks for offline filenames and local controls.
with open('glyphs.bin','wb') as out:
    for cp in [*range(32,127),*range(0x3000,0x3100),*range(0x4e00,0xa000)]:
        img=Image.new('L',(16,20))
        ImageDraw.Draw(img).text((0,9),chr(cp),font=font(16,False),anchor='lm',fill=255)
        px=np.asarray(img).reshape(-1,2)
        out.write(((px[:,0]&240)|(px[:,1]>>4)).tobytes())

# Offline library backdrop. Navigation, focus and filenames are drawn on PSP.
from PIL import ImageOps
img=Image.new('RGB',(480,272),'#101b21')
logo=asset('moodwave-logo',(23,21))
img.paste(logo,(16,11),logo)
text(img,48,21,'MoodWave',14,bold=True)
text(img,139,21,'/    歌单',13,'#b6c8c8')
draw=ImageDraw.Draw(img)
for y in [41,234]: draw.line((17,y,462,y),fill='#334049')
mask=Image.new('L',(576,576))
ImageDraw.Draw(mask).rounded_rectangle((0,0,575,575),36,255)
img.paste(record(),(18,55),mask.resize((144,144),Image.Resampling.LANCZOS))
for j,h in enumerate([5,12,7,10]):
    draw.line((20+j*3,253-h//2,20+j*3,253+h//2),fill='#42d8b2',width=2)
text(img,320,253,'○ 确认',12)
text(img,410,253,'× 返回',12)
Path('shelf.jpg').write_bytes(encode(img))

# Same turntable and native companion as the online mini player.
for playing in (False,True):
    img=Image.new('RGB',(480,272),'#151e24')
    img.paste(logo,(16,11),logo)
    text(img,47,21,'MoodWave PSP',14,bold=True)
    text(img,188,21,'记忆棒音乐',13,'#42d8b2')
    text(img,399,21,'△ 歌单',12,'#b6c8c8')
    draw=ImageDraw.Draw(img)
    draw.line((17,41,462,41),fill='#334049')
    vinyl(img,True,False,None,arm=False)
    text(img,17,64,'伴',18,'#42d8b2',True)
    text(img,48,64,'慢慢听，我在。',13,'#ffe3ae')
    text(img,17,213,'← 上一首       ○ '+('暂停' if playing else '播放')+'       → 下一首',13)
    text(img,17,248,'□ 收藏        × 返回',12,'#b6c8c8')
    text(img,348,250,'STILL HERE.',11,'#b6c8c8')
    Path('spin.jpg' if playing else 'rest.jpg').write_bytes(encode(img))

splash=Image.new('RGB',(480,272),'#101b21')
text(splash,200,136,'MoodWave PSP',25,'#42d8b2',True)
splash.save('PIC1.PNG')
# Create the offline input index from the installed pypinyin dictionary.
from pypinyin import lazy_pinyin
groups={}
for char in '周杰伦'+''.join(chr(i) for i in range(0x4e00,0xa000)):
    key=lazy_pinyin(char)[0].upper()
    if key.isascii() and key.isalpha() and char not in groups.get(key,''):
        groups[key]=groups.get(key,'')+char
Path('pinyin.txt').write_text(''.join(k+' '+v+'\n' for k,v in sorted(groups.items())),encoding='utf8')
