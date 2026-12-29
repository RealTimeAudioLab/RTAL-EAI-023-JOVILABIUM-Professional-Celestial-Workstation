/* SPDX-License-Identifier: GPL-3.0-only */
#include "../src/rtal_touch_queue.h"
#include <cassert>
#include <thread>
#include <cstdio>
int main(){
 RtalTouchQueue q; RtalTouchSample s{};
 assert(!q.pop(s));
 for(unsigned i=0;i<64;i++)assert(q.push({i,(int16_t)i,0,1}));
 assert(!q.push({64,0,0,0})&&q.drops()==1);
 for(unsigned i=0;i<64;i++){assert(q.pop(s));assert(s.ms==i&&s.x==(int16_t)i&&s.status==1);}
 assert(!q.pop(s));assert(q.push({65,0,0,0}));q.discard();assert(!q.pop(s));
 RtalTouchQueue live;constexpr unsigned count=200000;std::thread producer([&]{for(unsigned i=0;i<count;i++){RtalTouchSample v{i,(int16_t)(i%480),(int16_t)(i%272),(int8_t)(i%2)};while(!live.push(v))std::this_thread::yield();}});
 for(unsigned i=0;i<count;i++){while(!live.pop(s))std::this_thread::yield();assert(s.ms==i&&s.x==(int16_t)(i%480)&&s.y==(int16_t)(i%272)&&s.status==(int8_t)(i%2));}
 producer.join();assert(!live.pop(s));puts("SPSC QUEUE PASS capacity 64, overflow accounting, discard and 200000 ordered concurrent messages (producer retries only in this test)");
}
