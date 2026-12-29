/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../src/rtal_midi_io.cpp"
#include <vector>
#include <cassert>
static std::vector<jovi_midi_msg> received;static std::deque<uint8_t> output;
extern "C" int rtal_host_midi_rx(jovi_midi_msg m){received.push_back(m);return 1;}
extern "C" int rtal_host_midi_tx(uint8_t *s){if(output.empty())return 0;*s=output.front();output.pop_front();return 1;}
int main(){rtal_midi_io_begin();Serial1.rx={0x90,60,100,61,0,0xf8,0xc0,6};usbMidi.rx={{9,0x90,64,100},{15,0xfa,0,0},{0x19,0x90,65,100}};output={0xfa,0xf8,0xfc};rtal_midi_io_poll();assert(received.size()==6);assert(received[0].port==0&&received[0].a==60&&received[1].b==0&&received[3].a==6);assert(received[4].port==1&&received[5].st==0xfa);assert(Serial1.tx.size()==3&&usbMidi.tx.size()==3&&usbMidi.tx[2].byte1==0xfc);puts("MIDI IO MOCK PASS DIN running status, USB cable 0, RX/TX transport on both ports");}
