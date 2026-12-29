/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "rtal_panel.h"
#ifdef __cplusplus
extern "C" {
#endif
int rtal_host_start(void);
int rtal_host_panel_enable(void);
int rtal_host_panel_read(rtal_panel_frame_t *out);
int rtal_host_panel_send(rtal_panel_event_t e);
void rtal_host_command(const char *line);
int rtal_host_report(char *out);
#define RTAL_REPORT_SIZE 640
#ifdef __cplusplus
}
#endif
#include "rtal_midi.h"
#ifdef __cplusplus
extern "C" {
#endif
void rtal_host_midi_init(uint32_t config);
uint32_t rtal_host_midi_config(void);
unsigned rtal_host_midi_armed(void);
unsigned rtal_host_learn_get(unsigned part);
uint64_t rtal_host_learn_pack(void);
int rtal_host_learn_restore(uint64_t pack); /* before starting tasks */
unsigned rtal_host_midi_idle(void);
int rtal_host_midi_rx(jovi_midi_msg msg);
int rtal_host_midi_tx(uint8_t *status);
void rtal_host_midi_overflow(void);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
int rtal_host_library_send(const char *s);
#ifdef __cplusplus
}
#endif
