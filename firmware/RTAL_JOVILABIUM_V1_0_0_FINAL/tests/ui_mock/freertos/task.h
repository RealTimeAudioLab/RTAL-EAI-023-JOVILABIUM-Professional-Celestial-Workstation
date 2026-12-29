#pragma once
inline void vTaskDelay(int){}
inline int xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,void*,int){return 1;}

inline unsigned uxTaskGetStackHighWaterMark(void*){return 3072;}
