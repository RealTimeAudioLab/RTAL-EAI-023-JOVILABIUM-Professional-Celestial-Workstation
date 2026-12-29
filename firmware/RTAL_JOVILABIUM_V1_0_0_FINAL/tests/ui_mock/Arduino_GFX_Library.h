#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <algorithm>
#include <cstdlib>
#define GFX_NOT_DEFINED -1
// Stub only: records draw primitives, checks text bounds; not a device simulator.
inline FILE *trace=nullptr;
inline unsigned text_calls=0,rect_clipped=0;
#define RTAL_UI_MOCK 1
inline void jovi_studio_text_audit(int x,int y,const char*s,unsigned size,int w,int h){text_calls++;if(x<0||y<0||x+w>480||y+h>272){fprintf(stderr,"STUDIO TEXT BOUNDS %d %d %d %d size=%u %s\n",x,y,w,h,size,s);assert(false);}}
class Arduino_ESP32QSPI{public: Arduino_ESP32QSPI(int,int,int,int,int,int){}};
class Arduino_NV3041A{public:Arduino_NV3041A(Arduino_ESP32QSPI*,int,int,bool){} bool begin(int){return true;} void fillScreen(uint16_t){} void draw16bitRGBBitmap(int,int,uint16_t*,int,int){}};
class Arduino_Canvas{
protected:uint16_t *_framebuffer=nullptr;
int width,height,tx=0,ty=0,sz=1;uint16_t tc=0;
public:Arduino_Canvas(int w,int h,void*):width(w),height(h){}
uint16_t*getFramebuffer(){return _framebuffer;}
void fillScreen(uint16_t c){fillRect(0,0,width,height,c);}
void fillRect(int x,int y,int w,int h,uint16_t c){if(w<=0||h<=0)return;if(x<0||y<0||x+w>width||y+h>height)rect_clipped++;if(_framebuffer)for(int yy=std::max(0,y);yy<std::min(height,y+h);yy++)for(int xx=std::max(0,x);xx<std::min(width,x+w);xx++)_framebuffer[yy*width+xx]=c;if(trace)fprintf(trace,"F\t%d\t%d\t%d\t%d\t%u\n",x,y,w,h,c);}
void pixel(int x,int y,uint16_t c){if(_framebuffer&&x>=0&&x<width&&y>=0&&y<height)_framebuffer[y*width+x]=c;}
void drawRect(int x,int y,int w,int h,uint16_t c){for(int i=0;i<w;i++){pixel(x+i,y,c);pixel(x+i,y+h-1,c);}for(int i=0;i<h;i++){pixel(x,y+i,c);pixel(x+w-1,y+i,c);}if(trace)fprintf(trace,"R\t%d\t%d\t%d\t%d\t%u\n",x,y,w,h,c);}
void drawLine(int x,int y,int a,int b,uint16_t c){if(trace)fprintf(trace,"L\t%d\t%d\t%d\t%d\t%u\n",x,y,a,b,c);int dx=abs(a-x),sx=x<a?1:-1,dy=-abs(b-y),sy=y<b?1:-1,e=dx+dy;for(;;){pixel(x,y,c);if(x==a&&y==b)break;int e2=2*e;if(e2>=dy){e+=dy;x+=sx;}if(e2<=dx){e+=dx;y+=sy;}}}
void fillCircle(int x,int y,int r,uint16_t c){for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)pixel(x+i,y+j,c);if(trace)fprintf(trace,"C\t%d\t%d\t%d\t%u\n",x,y,r,c);}
void setTextColor(uint16_t c){tc=c;}void setTextColor(uint16_t c,uint16_t){tc=c;}
void setTextSize(int s){sz=s;}void setCursor(int x,int y){tx=x;ty=y;}
void print(const char*s){text_calls++;if(!(tx>=0&&ty>=0&&tx+(int)strlen(s)*6*sz<=width&&ty+8*sz<=height)){fprintf(stderr,"TEXT BOUNDS %d %d %d %s\n",tx,ty,sz,s);assert(false);}if(trace)fprintf(trace,"T\t%d\t%d\t%d\t%u\t%s\n",tx,ty,sz,tc,s);}
};
