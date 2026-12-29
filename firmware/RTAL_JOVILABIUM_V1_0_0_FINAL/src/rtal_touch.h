/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
bool rtal_touch_begin();
bool rtal_touch_start();
void rtal_touch_stats();


// Preferences is owned by Arduino setup/loop, never by audio or GUI.
void rtal_touch_step_init(unsigned value,bool available);
unsigned rtal_touch_step();
unsigned rtal_touch_step_saved();
bool rtal_touch_step_idle();
void rtal_touch_step_result(unsigned value,bool ok);
