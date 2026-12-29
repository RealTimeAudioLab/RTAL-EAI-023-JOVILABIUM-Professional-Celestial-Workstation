/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_seq_ui.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    unsigned checks=0;
    for(unsigned mode=0;mode<=SEQ_FX;mode++)for(unsigned variant=0;variant<3;variant++){
        rtal_seq_view_t s={0};s.mode=mode;s.count=mode==SEQ_CHORD||mode==SEQ_ORDER?8:mode==SEQ_BASS?8+4*variant:16;s.bars=mode==SEQ_CHORD?variant:0;
        rtal_seq_cell_t c[24];unsigned n=rtal_seq_cells(&s,c);assert(n<=24);
        for(unsigned i=0;i<n;i++){assert(c[i].x>=0&&c[i].y>=136&&c[i].x+c[i].w<=480&&c[i].y+c[i].h<=220);for(unsigned j=0;j<i;j++)assert(c[i].x>=c[j].x+c[j].w||c[j].x>=c[i].x+c[i].w||c[i].y>=c[j].y+c[j].h||c[j].y>=c[i].y+c[i].h);}
        for(int y=0;y<272;y++)for(int x=0;x<480;x++){
            int expected=-1;for(unsigned i=0;i<n;i++)if(x>=c[i].x&&x<c[i].x+c[i].w&&y>=c[i].y&&y<c[i].y+c[i].h&&c[i].action!=255)expected=c[i].action;
            assert(rtal_seq_hit(&s,x,y)==expected);checks++;
        }
    }
    printf("SEQUENCE GEOMETRY PASS %u screen coordinates, no overlaps, no out-of-body controls, inactive cells cannot dispatch\n",checks);
}
