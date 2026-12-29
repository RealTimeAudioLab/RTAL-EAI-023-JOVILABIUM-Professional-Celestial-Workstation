/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "orrery/dock/hb_module.h"
#ifdef __cplusplus
extern "C" {
#endif
extern const hb_module_t orrery_module;
typedef struct { uint32_t rejected, release_refused, command_errors, event_errors, parallel_blocks, parallel_inline, parallel_fallbacks, parallel_failed, seq_faults, seq_dropped, seq_base_errors, rejected_notes, backend_errors, owned_notes, running, pending, clipped, clamped; int32_t last_error; } rtal_engine_diag_t;
int rtal_memory_prepare(void);
uint32_t rtal_memory_bytes(void);
uint32_t rtal_memory_internal_bytes(void);
uint32_t rtal_memory_psram_bytes(void);
int rtal_memory_ready(void);
unsigned rtal_setup_count(void);
unsigned rtal_current_setup(void);
const char *rtal_setup_name(unsigned n);
void rtal_load(unsigned n);
void rtal_play(void);
void rtal_benchmark_play(unsigned mode);
void rtal_stop(void);
void rtal_panic(void);
void rtal_live_release(void);
void rtal_diag(rtal_engine_diag_t *d);
typedef struct { uint32_t enabled,reserve,denied,reclaimed,mask; uint32_t cap[5], voices[5], owned[5], cost[5]; } rtal_resource_t;
void rtal_resource_mode(unsigned enabled);
void rtal_resource(rtal_resource_t *r);
void rtal_render(int32_t *out, uint32_t frames);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
extern "C" {
#endif
int rtal_midi_prepare(void);
void rtal_midi_clear(void);
void rtal_midi_release(unsigned port,unsigned part,unsigned ch);
int rtal_midi_note(unsigned port,unsigned part,unsigned ch,unsigned key,unsigned vel);
void rtal_midi_cc(unsigned port,unsigned part,unsigned ch,unsigned cc,unsigned val);
void rtal_midi_bend(unsigned port,unsigned part,unsigned ch,unsigned value);
void rtal_midi_level(unsigned part,unsigned value);
void rtal_mix_level(unsigned part,int value,int relative);
void rtal_mix_solo(unsigned part,unsigned on);
void rtal_mix_macro(unsigned macro,unsigned value);
void rtal_mix_flags(unsigned *mute_mask,unsigned *solo_mask); /* intended state, MIDI part order */
void rtal_midi_tempo(unsigned bpm);
void rtal_midi_continue(void);
void rtal_midi_position(uint32_t *quarter,unsigned *unit,unsigned *run);
int rtal_midi_quiet(void);
void rtal_midi_section(unsigned s);
void rtal_midi_mute(unsigned part,unsigned on);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
extern "C" {
#endif
void rtal_record_export(uint8_t *out);
uint32_t rtal_pc_context(void);
int rtal_pc_record_valid(const uint8_t *in);
int rtal_record_import(const uint8_t *in);
void rtal_factory_recall(unsigned n);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
void rtal_library_restart(void);
unsigned rtal_library_running(void);
#ifdef __cplusplus
}
#endif
