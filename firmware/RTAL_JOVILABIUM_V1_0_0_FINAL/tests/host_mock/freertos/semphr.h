#pragma once
typedef void *SemaphoreHandle_t;
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void){return (void*)1;}
static inline int xSemaphoreTake(SemaphoreHandle_t t,unsigned n){(void)t;(void)n;return 1;}
static inline int xSemaphoreGive(SemaphoreHandle_t t){(void)t;return 1;}
static inline void vSemaphoreDelete(SemaphoreHandle_t t){(void)t;}
