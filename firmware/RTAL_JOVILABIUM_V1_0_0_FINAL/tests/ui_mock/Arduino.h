#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#define LOW 0
#define HIGH 1
#define OUTPUT 1
#define INPUT 0
#define OUTPUT_OPEN_DRAIN 3
inline void pinMode(int,int){}
inline void digitalWrite(int,int){}
inline void delay(unsigned){}
inline uint32_t mockMillis=100;
inline uint32_t millis(){return mockMillis;}
struct SerialMock {template<class... A> void printf(const char*,A...){} void begin(unsigned){} void println(const char*){} int available(){return 0;} int read(){return -1;}};
inline SerialMock Serial;
#define SERIAL_8N1 0
#include <deque>
struct Serial1Mock {std::deque<uint8_t> rx,tx;void setRxBufferSize(unsigned){}void begin(unsigned,int,int,int){}int available(){return rx.size();}int read(){if(rx.empty())return -1;int b=rx.front();rx.pop_front();return b;}int availableForWrite(){return 1;}size_t write(uint8_t b){tx.push_back(b);return 1;}};
inline Serial1Mock Serial1;
inline uint32_t micros(){return mockMillis*1000u;}
