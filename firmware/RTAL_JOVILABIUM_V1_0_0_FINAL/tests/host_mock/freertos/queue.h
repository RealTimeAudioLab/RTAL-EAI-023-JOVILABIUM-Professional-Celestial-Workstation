#pragma once
#include <stdlib.h>
#include <string.h>
typedef struct Q {unsigned cap,size,count,head,tail;unsigned char *data;} *QueueHandle_t;
static inline QueueHandle_t xQueueCreate(unsigned c,unsigned s){QueueHandle_t q=calloc(1,sizeof *q);q->cap=c;q->size=s;q->data=calloc(c,s);return q;}
static inline int xQueueSend(QueueHandle_t q,const void *m,unsigned timeout){(void)timeout;if(!q||q->count>=q->cap)return 0;memcpy(q->data+q->head*q->size,m,q->size);q->head=(q->head+1)%q->cap;q->count++;return 1;}
static inline int xQueueReceive(QueueHandle_t q,void*m,unsigned timeout){(void)timeout;if(!q||!q->count)return 0;memcpy(m,q->data+q->tail*q->size,q->size);q->tail=(q->tail+1)%q->cap;q->count--;return 1;}
static inline unsigned uxQueueMessagesWaiting(QueueHandle_t q){return q?q->count:0;}
static inline int xQueueReset(QueueHandle_t q){q->count=q->head=q->tail=0;return 1;}
