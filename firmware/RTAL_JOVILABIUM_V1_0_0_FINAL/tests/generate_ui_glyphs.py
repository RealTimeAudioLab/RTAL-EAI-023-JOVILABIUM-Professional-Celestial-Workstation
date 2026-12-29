#!/usr/bin/env python3
# Native-resolution 2-bit coverage, generated from Lato under OFL-1.1.
# No outline font files are required by or shipped with firmware.
from PIL import Image, ImageFont, ImageDraw
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[1]
fontdir=Path(sys.argv[1]) if len(sys.argv)>1 else Path('/usr/share/fonts/truetype/lato')
lines=['/* Derived raster data from Lato; OFL-1.1, docs/UI_LATO_LICENSE.txt. */','#pragma once','#include <stdint.h>','struct JoviGlyph { uint8_t advance; uint32_t lo[24], hi[24]; };']
# High-resolution rasterization then area downsampling to avoid thresholded/jagged strokes.
# Keep old cell heights for all existing controls, add an intermediate header size.
for j,(size,h,baseline,style) in enumerate([(11,10,8,'Medium'),(17,16,12,'Semibold'),(26,24,19,'Semibold'),(22,20,16,'Semibold'),(13,12,9,'Medium')],1):
 f=ImageFont.truetype(str(fontdir/('Lato-'+style+'.ttf')),size*4)
 lines.append(f'static const JoviGlyph jovi_glyph_{j}[95] = {{')
 for code in range(32,127):
  ch=chr(code); advance=max(2,round(f.getlength(ch)/4)); assert advance<=32
  im=Image.new('L',(advance*4,h*4));ImageDraw.Draw(im).text((0,baseline*4),ch,font=f,anchor='ls',fill=255)
  im=im.resize((advance,h),Image.Resampling.BOX)
  lo=[];hi=[]
  for y in range(h):
   cov=[min(3,(im.getpixel((x,y))*3+127)//255) for x in range(advance)]
   lo.append(sum((a&1)<<x for x,a in enumerate(cov)));hi.append(sum((a>>1)<<x for x,a in enumerate(cov)))
  lines.append('  {%d,{%s},{%s}},'%(advance,','.join(hex(r) for r in lo),','.join(hex(r) for r in hi)))
 lines.append('};')
lines += ['static inline unsigned jovi_font_height(unsigned s){return s==1?10:s==2?16:s==4?20:s==5?12:24;}','static inline const JoviGlyph& jovi_glyph(unsigned s,unsigned c){if(c<32||c>126)c=63;return (s==1?jovi_glyph_1:s==2?jovi_glyph_2:s==4?jovi_glyph_4:s==5?jovi_glyph_5:jovi_glyph_3)[c-32];}', 'static inline int jovi_text_width(const char*s,unsigned size){int w=0;for(;*s;s++)w+=jovi_glyph(size,(unsigned char)*s).advance;return w;}']
(root/'src/rtal_ui_glyphs.h').write_text('\n'.join(lines)+'\n')
