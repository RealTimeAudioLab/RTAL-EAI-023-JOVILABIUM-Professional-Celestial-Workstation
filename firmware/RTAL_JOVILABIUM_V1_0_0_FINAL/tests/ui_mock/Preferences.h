#pragma once
#include <cstdint>
#include <cstring>
#include <cassert>
// Native stub only, not linked to firmware. Simulate a single persistent byte.
class Preferences {
public:
    inline static unsigned writes=0;
    inline static bool available=true, failWrite=false;
    inline static uint8_t stored=0;
    inline static uint32_t sessionStored=0;inline static unsigned sessionWrites=0;
    inline static uint32_t midiStored=0;inline static unsigned midiWrites=0;
    inline static uint64_t mapStored=UINT64_MAX;inline static unsigned mapWrites=0;
    uint64_t getULong64(const char*key,uint64_t fallback){assert(!strcmp(key,"midi_map"));return mapStored==UINT64_MAX?fallback:mapStored;}
    size_t putULong64(const char*key,uint64_t v){assert(!strcmp(key,"midi_map"));mapWrites++;if(failWrite)return 0;mapStored=v;return 8;}
    uint32_t getUInt(const char* key,uint32_t fallback){if(!strcmp(key,"last_setup"))return sessionStored;assert(!strcmp(key,"midi_cfg"));return midiStored?midiStored:fallback;}
    size_t putUInt(const char* key,uint32_t v){if(!strcmp(key,"last_setup")){sessionWrites++;if(failWrite)return 0;sessionStored=v;return 4;}assert(!strcmp(key,"midi_cfg"));midiWrites++;if(failWrite)return 0;midiStored=v;return 4;}
    bool begin(const char* ns,bool readonly){assert(!strcmp(ns,"rtal_jovi")&&!readonly);return available;}
    bool isKey(const char* key){assert(!strcmp(key,"edit_step"));return stored!=0;}
    uint8_t getUChar(const char* key,uint8_t fallback){return isKey(key)?stored:fallback;}
    size_t putUChar(const char* key,uint8_t v){assert(!strcmp(key,"edit_step"));writes++;if(failWrite)return 0;stored=v;return 1;}
};
