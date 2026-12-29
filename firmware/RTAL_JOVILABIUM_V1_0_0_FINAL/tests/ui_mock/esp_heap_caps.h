#pragma once
#include <cstdlib>
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
inline void*heap_caps_malloc(size_t n,unsigned){return malloc(n);}
inline void*heap_caps_calloc(size_t n,size_t s,unsigned){return calloc(n,s);}

#define MALLOC_CAP_INTERNAL 4
inline size_t heap_caps_get_free_size(unsigned){return 60000;}
inline size_t heap_caps_get_largest_free_block(unsigned){return 30000;}
