#pragma once
#include "FreeRTOS.h"
typedef void *TaskHandle_t;
static inline int xTaskCreatePinnedToCore(void(*f)(void*),const char*n,unsigned s,void*a,unsigned p,TaskHandle_t*t,int c){(void)f;(void)n;(void)s;(void)a;(void)p;(void)c;if(t)*t=(void*)1;return 1;}
static inline void vTaskDelay(unsigned t){(void)t;}
static inline void vTaskDelete(TaskHandle_t t){(void)t;}
static inline unsigned uxTaskGetStackHighWaterMark(TaskHandle_t t){(void)t;return 4096;}
static inline unsigned ulTaskNotifyTake(unsigned a,unsigned b){(void)a;(void)b;return 1;}
static inline void xTaskNotifyGive(TaskHandle_t t){(void)t;}
static inline int xPortGetCoreID(void){return 1;}
