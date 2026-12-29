#!/usr/bin/env python3
"""Optional desktop preview from the actual UI mock's TSV draw commands.
Coordinates and RGB565 colors are real; glyphs are an approximation of GFX.
Requires Pillow and DejaVu Sans Mono. Does not simulate LCD/GT911 timing.
"""
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import sys
font = ImageFont.truetype('DejaVuSansMono.ttf', 8)
def rgb(c):
    return ((c>>11)*255//31, ((c>>5)&63)*255//63, (c&31)*255//31)
def glyph(ch):
    im=Image.new('L',(5,7),0)
    ImageDraw.Draw(im).text((0,-2),ch,font=font,fill=255)
    return im.point(lambda x:255 if x>100 else 0)
im=Image.new('RGB',(480,272));d=ImageDraw.Draw(im)
for line in Path(sys.argv[1]).read_text().splitlines():
    parts=line.split('\t');k=parts[0]
    if k=='T':
        x,y,sz,c=map(int,parts[1:5]);s=parts[5]
        for i,ch in enumerate(s):
            mask=glyph(ch).resize((5*sz,7*sz),Image.Resampling.NEAREST)
            im.paste(rgb(c),(x+i*6*sz,y),mask)
    elif k in ('F','R'):
        x,y,w,h,c=map(int,parts[1:]);rect=(x,y,x+w-1,y+h-1)
        if k=='F':d.rectangle(rect,fill=rgb(c))
        else:d.rectangle(rect,outline=rgb(c))
    elif k=='L':
        x,y,a,b,c=map(int,parts[1:]);d.line((x,y,a,b),fill=rgb(c))
    elif k=='C':
        x,y,r,c=map(int,parts[1:]);d.ellipse((x-r,y-r,x+r,y+r),fill=rgb(c))
scale=int(sys.argv[3]) if len(sys.argv)>3 else 2
im.resize((480*scale,272*scale),Image.Resampling.NEAREST).save(sys.argv[2])
