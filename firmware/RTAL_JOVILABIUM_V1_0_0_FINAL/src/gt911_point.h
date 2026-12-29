/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
// Eight bytes beginning at 0x814F: track, Xlo, Xhi, Ylo, Yhi, size, reserved.
static inline void gt911DecodePoint(const uint8_t *p,int &x,int &y){
    x=(int)p[1]|((int)p[2]<<8); y=(int)p[3]|((int)p[4]<<8);
}
static inline bool gt911MapPoint(int &x,int &y,bool swap,bool flipX,bool flipY){
    if(swap){int t=x;x=y;y=t;}
    if(flipX)x=479-x;if(flipY)y=271-y;
    return x>=0&&x<480&&y>=0&&y<272;
}
