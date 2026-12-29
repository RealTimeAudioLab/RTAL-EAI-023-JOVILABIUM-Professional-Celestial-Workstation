/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <atomic>
#include <stdint.h>
// One producer (GT911 task), one consumer (GUI owner). Never overwrite an
// unread release. On overflow the consumer cancels its gesture and resyncs.
struct RtalTouchSample { uint32_t ms; int16_t x,y; int8_t status; };
class RtalTouchQueue {
    static constexpr unsigned N=64;
    RtalTouchSample data[N]{};
    std::atomic<uint32_t> head{0},tail{0},lost{0};
public:
    bool push(RtalTouchSample s){
        uint32_t h=head.load(std::memory_order_relaxed);
        if(h-tail.load(std::memory_order_acquire)>=N){lost.fetch_add(1,std::memory_order_relaxed);return false;}
        data[h%N]=s;head.store(h+1,std::memory_order_release);return true;
    }
    bool pop(RtalTouchSample &s){
        uint32_t t=tail.load(std::memory_order_relaxed);
        if(t==head.load(std::memory_order_acquire))return false;
        s=data[t%N];tail.store(t+1,std::memory_order_release);return true;
    }
    void discard(){tail.store(head.load(std::memory_order_acquire),std::memory_order_release);}
    uint32_t drops()const{return lost.load(std::memory_order_relaxed);}
};
