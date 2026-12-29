/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
void rtal_midi_io_begin();
void rtal_midi_io_start();
void rtal_midi_io_poll();
void rtal_midi_io_stats();
uint32_t rtal_midi_io_last_input();
