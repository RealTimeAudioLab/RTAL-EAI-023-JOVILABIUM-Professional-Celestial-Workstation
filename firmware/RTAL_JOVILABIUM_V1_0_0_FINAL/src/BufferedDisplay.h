/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include "rtal_celestial.h"
#include "rtal_ui_glyphs.h"
#include "rtal_logo_glyphs.h"
namespace fmui {
// Arduino_GFX 1.6.7 Arduino_Canvas exposes its framebuffer to subclasses.
// All rendering stays on Core 0; only short contiguous RGB565 strips go to QSPI.
class PsramCanvas : public Arduino_Canvas {
public:
 static constexpr int W=480,H=272,Rows=8,Strips=H/Rows;
 PsramCanvas():Arduino_Canvas(W,H,nullptr){}
 bool allocate(){if(!_framebuffer)_framebuffer=static_cast<uint16_t*>(heap_caps_malloc(W*H*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));return _framebuffer!=nullptr;}
};
class BufferedDisplay {
 PsramCanvas canvas;
 uint64_t dirty=0, sent=0; uint32_t hashes[PsramCanvas::Strips]={};unsigned next=0;int x=0,y=0,sz=1;
 uint16_t encode(uint16_t c)const{return c;}
 void mark(int top,int height){if(height<=0)return;int a=std::max(0,top),b=std::min(int(PsramCanvas::H),top+height);if(a>=b)return;for(int s=a/PsramCanvas::Rows;s<=(b-1)/PsramCanvas::Rows;++s)dirty|=uint64_t(1)<<s;}
public:
 static constexpr unsigned Bytes=PsramCanvas::W*PsramCanvas::H*2;
 bool begin(){if(!canvas.allocate())return false;fillScreen(0);return true;}
 bool ready(){return canvas.getFramebuffer()!=nullptr;}
 unsigned pending()const{unsigned n=0;for(uint64_t d=dirty;d;d&=d-1)++n;return n;}
 void fillScreen(uint16_t c){canvas.fillScreen(encode(c));mark(0,PsramCanvas::H);}
 void fillRect(int x,int y,int w,int h,uint16_t c){canvas.fillRect(x,y,w,h,encode(c));if(w>0)mark(y,h);}
 void drawRect(int x,int y,int w,int h,uint16_t c){canvas.drawRect(x,y,w,h,encode(c));if(w>0)mark(y,h);}
 void drawLine(int x,int y,int a,int b,uint16_t c){canvas.drawLine(x,y,a,b,encode(c));mark(std::min(y,b),std::abs(y-b)+1);}
 void fillCircle(int x,int y,int r,uint16_t c){canvas.fillCircle(x,y,r,encode(c));mark(y-r,2*r+1);}
 void setTextColor(uint16_t c){canvas.setTextColor(encode(c));}
 void setTextColor(uint16_t c,uint16_t bg){canvas.setTextColor(encode(c),encode(bg));}
 void setTextSize(int s){sz=s;canvas.setTextSize(s);}
 void setCursor(int a,int b){x=a;y=b;canvas.setCursor(a,b);}
 void print(const char*s){canvas.print(s);if(*s){int columns=std::max(1,PsramCanvas::W/(6*sz));int start=std::max(0,x)/(6*sz);int lines=1+(start+int(std::strlen(s))-1)/columns;mark(y,lines*8*sz);}}
 // Native-size proportional glyphs with four coverage levels (0, 1/3, 2/3, 1).
 // Blend directly against the existing RGB565 framebuffer; no extra buffer.
 static uint16_t blend565(uint16_t bg,uint16_t fg,unsigned a){
    if(!a)return bg;if(a>=3)return fg;unsigned b=3-a;
    unsigned r=(((bg>>11)*b+(fg>>11)*a+1)/3);
    unsigned g=((((bg>>5)&63)*b+((fg>>5)&63)*a+1)/3);
    unsigned bl=(((bg&31)*b+(fg&31)*a+1)/3);
    return uint16_t((r<<11)|(g<<5)|bl);
 }
 void studioText(int x,int y,const char*s,uint16_t c,unsigned size){
    const int h=(int)jovi_font_height(size);
#ifdef RTAL_UI_MOCK
    jovi_studio_text_audit(x,y,s,size,jovi_text_width(s,size),h);
#endif
    if(y<0||y+h>PsramCanvas::H)return;
    int start=x;
    for(;*s;s++){
      const auto &g=jovi_glyph(size,(unsigned char)*s);
      if(x<0||x+g.advance>PsramCanvas::W)break;
      for(int row=0;row<h;row++){
        uint32_t lo=g.lo[row],hi=g.hi[row];unsigned col=0;
        uint16_t *dst=canvas.getFramebuffer()+(y+row)*PsramCanvas::W+x;
        while((lo|hi)&&col<g.advance){unsigned a=(lo&1u)|((hi&1u)<<1);if(a){uint16_t out=a==3?c:blend565(dst[col],c,a);dst[col]=out;
#ifdef RTAL_UI_MOCK
          canvas.fillRect(x+col,y+row,1,1,out);
#endif
        }lo>>=1;hi>>=1;col++;}
      }
      x+=g.advance;
    }
    if(x>start)mark(y,h);
 }
 // Retain the approved JOVILABIUM wordmark exactly as drawn in V0.7B.
 void logoText(int x,int y,const char*s,uint16_t c,unsigned size){
    int h=size==2?16:24;
#ifdef RTAL_UI_MOCK
    jovi_studio_text_audit(x,y,s,size,jovi_logo_width(s,size),h);
#endif
    if(y<0||y+h>PsramCanvas::H)return;
    for(;*s;s++){
      const auto &g=jovi_logo_glyph(size,*s);if(x<0||x+g.advance>PsramCanvas::W)break;
      for(int row=0;row<h;row++){uint32_t bits=g.rows[row];for(unsigned col=0;bits&&col<g.advance;col++,bits>>=1){if(!(bits&1))continue;canvas.getFramebuffer()[(y+row)*PsramCanvas::W+x+col]=c;
#ifdef RTAL_UI_MOCK
          canvas.fillRect(x+col,y+row,1,1,c);
#endif
      }}x+=g.advance;
    }mark(y,h);
 }
 // One transfer per control iteration. Round-robin prevents a changing header
 // from starving other strips. Drawing during a pending transfer is serialized.
 template<class LCD> bool flushOne(LCD&lcd){if(!dirty||!ready())return false;for(unsigned i=0;i<PsramCanvas::Strips;++i){unsigned s=(next+i)%PsramCanvas::Strips;uint64_t bit=uint64_t(1)<<s;if(!(dirty&bit))continue;int row=s*PsramCanvas::Rows; const uint16_t *pixels=canvas.getFramebuffer()+row*PsramCanvas::W;uint32_t h=2166136261u;for(int j=0;j<PsramCanvas::W*PsramCanvas::Rows;j++)h=(h^pixels[j])*16777619u;dirty&=~bit;next=(s+1)%PsramCanvas::Strips;if((sent&bit)&&hashes[s]==h) return false;lcd.draw16bitRGBBitmap(0,row,const_cast<uint16_t*>(pixels),PsramCanvas::W,PsramCanvas::Rows);hashes[s]=h;sent|=bit;return true;}return false;}
};
}
