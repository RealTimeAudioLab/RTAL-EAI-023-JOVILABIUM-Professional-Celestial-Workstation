/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include <string.h>
#include "rtal_seq_ui.h"
#ifdef __cplusplus
extern "C" {
#endif
#define RTAL_PANEL_OPS 192
#define RTAL_PANEL_TEXT 48
/* Pure value snapshot; no pointers to live engine state. */
typedef struct { int16_t x,y,w,h; uint16_t color; uint8_t text,center,big; char s[RTAL_PANEL_TEXT]; } rtal_panel_op_t;
typedef struct { uint32_t seq, count, overflow, pc_tag, pc_epoch; uint16_t tempo,fx_cut; uint8_t fx_res,fx_lead,fx_box; uint8_t page,setup,running,pending,oct,latch,section,section_next,volume,bench,fxshift; uint32_t work_max,late,denied; uint8_t mix_level[5],mix_peak[6],mix_mute,mix_solo; uint8_t leds[41]; char name[24]; rtal_seq_view_t sequence; rtal_panel_op_t op[RTAL_PANEL_OPS]; } rtal_panel_frame_t;
/* Only compare visible state, not sequence or unused op slots. */
static inline int rtal_panel_visual_equal(const rtal_panel_frame_t *a,const rtal_panel_frame_t *b,int system_view){
    if(a->count!=b->count || a->count>RTAL_PANEL_OPS || a->tempo!=b->tempo ||
       a->fx_cut!=b->fx_cut || a->fx_res!=b->fx_res || a->fx_lead!=b->fx_lead || a->fx_box!=b->fx_box ||
       a->page!=b->page || a->setup!=b->setup || a->running!=b->running || a->pending!=b->pending ||
       a->oct!=b->oct || a->latch!=b->latch || a->section!=b->section || a->section_next!=b->section_next ||
       a->volume!=b->volume || a->bench!=b->bench || a->fxshift!=b->fxshift ||
       memcmp(a->leds,b->leds,sizeof a->leds) || memcmp(a->name,b->name,sizeof a->name)) return 0;
    if(a->page==5 && (memcmp(a->mix_level,b->mix_level,5)||memcmp(a->mix_peak,b->mix_peak,6)||a->mix_mute!=b->mix_mute||a->mix_solo!=b->mix_solo))return 0;
    if(memcmp(&a->sequence,&b->sequence,sizeof a->sequence))return 0;
    if(system_view && (a->work_max!=b->work_max || a->late!=b->late || a->denied!=b->denied || a->overflow!=b->overflow)) return 0;
    return memcmp(a->op,b->op,a->count*sizeof a->op[0])==0;
}
enum { RTAL_PAGE, RTAL_BUTTON, RTAL_ENCODER, RTAL_KEY, RTAL_PRESET, RTAL_TRANSPORT, RTAL_SECTION, RTAL_VOLUME, RTAL_RELEASE, RTAL_PARAM_STEP, RTAL_MIDI_CONFIG, RTAL_LIBRARY, RTAL_MIX, RTAL_SEQUENCE };
/* RTAL_MIX id: absolute 0..5, relative 8..13, mute toggle 16..20, solo toggle 24..28, all back 32. Part order MIDI; 5=master. */
typedef struct { uint8_t kind,id; int16_t value; } rtal_panel_event_t;
void rtal_panel_capture(rtal_panel_frame_t *f);
void rtal_panel_fill(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t c);
void rtal_panel_text(int32_t x,int32_t y,int32_t w,uint32_t big,const char*s,uint16_t c,uint32_t center);
void rtal_panel_led(uint32_t id,uint32_t on);
int rtal_panel_apply(rtal_panel_event_t e);
#ifdef __cplusplus
}
#endif
