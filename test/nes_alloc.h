#pragma once
#include <stdlib.h>
void *nes_test_malloc(size_t size);
void *nes_test_calloc(size_t count, size_t size);
#define malloc nes_test_malloc
#define calloc nes_test_calloc
