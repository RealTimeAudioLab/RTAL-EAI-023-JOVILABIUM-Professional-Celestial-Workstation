#pragma once
#include <cstdint>
struct WireMock {void beginTransmission(uint8_t){} void write(uint8_t){} int endTransmission(bool=true){return 0;} unsigned requestFrom(uint8_t,uint8_t n){return n;} int read(){return 0;} bool begin(int,int,int){return true;} void setTimeOut(int){}};
inline WireMock Wire;
