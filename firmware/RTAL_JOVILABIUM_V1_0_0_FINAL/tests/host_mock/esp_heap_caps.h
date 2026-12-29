#pragma once
#include <stdlib.h>
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_SPIRAM 4
static inline size_t heap_caps_get_free_size(unsigned c){(void)c;return 50000;}
static inline size_t heap_caps_get_largest_free_block(unsigned c){(void)c;return 30000;}
static inline void* heap_caps_calloc(size_t n,size_t s,unsigned c){(void)c;return calloc(n,s);}
