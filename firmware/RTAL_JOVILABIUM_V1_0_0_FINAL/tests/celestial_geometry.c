/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_celestial.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned long all=0,active=0;
    for(unsigned page=0;page<12;page++){
        int bottom=rtal_celestial_knob_bottom(page),by=rtal_celestial_button_y(page);
        assert(bottom==136||bottom==151||bottom==166);assert(by>=112&&bottom-by>=24);assert(bottom<195);
        for(int y=0;y<272;y++)for(int x=0;x<480;x++){
            int l=x%120,dir=99,k=rtal_celestial_hit(page,x,y,&dir);
            int valid=y>=79&&y<bottom&&l>=3&&l<117&&(y<by||l<57||l>=63);
            assert((k>=0)==valid);if(valid){assert(k==x/120);assert(dir==(y<by?0:l<57?-1:1));active++;}all++;
        }
        assert(rtal_celestial_lower_y(page,128)==bottom);assert(rtal_celestial_lower_y(page,240)==220);
    }
    assert(rtal_rgb565(255,0,0)==0xf800);assert(rtal_rgb565(0,255,0)==0x07e0);assert(rtal_rgb565(0,0,255)==0x001f);
    for(unsigned m=0;m<4;m++){
        static unsigned char seen[65536];for(unsigned c=0;c<65536;c++)seen[c]=0;
        for(unsigned c=0;c<65536;c++){
            unsigned expected=c;if(m&1)expected=((c%32)*2048)+(c&2016)+(c/2048);if(m&2)expected=(expected/256)+(expected%256)*256;
            unsigned v=rtal_color_encode(c,m);assert(v==expected&&!seen[v]);seen[v]=1;
        }
        assert(rtal_color_encode(0,m)==0&&rtal_color_encode(65535,m)==65535);
    }
    printf("CELESTIAL GEOMETRY PASS %lu page/pixel combinations, %lu active parameter pixels\n",all,active);
    puts("RGB565 PASS 262144 colour/mode combinations, each mode bijective; RGB primaries and white/black PASS");
}
