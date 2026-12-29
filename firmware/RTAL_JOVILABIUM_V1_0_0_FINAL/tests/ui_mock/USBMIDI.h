#pragma once
#include <cstdint>
#include <deque>
struct midiEventPacket_t {uint8_t header,byte1,byte2,byte3;};
struct USBMIDI {std::deque<midiEventPacket_t> rx,tx;explicit USBMIDI(const char*){}void begin(){}bool readPacket(midiEventPacket_t*p){if(rx.empty())return false;*p=rx.front();rx.pop_front();return true;}bool writePacket(midiEventPacket_t*p){tx.push_back(*p);return true;}};
