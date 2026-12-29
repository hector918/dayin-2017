#pragma once
#include <stdint.h>
#define MIC_LIMIT (8*16000)
typedef struct {
    uint32_t count;
    int16_t pcm[MIC_LIMIT];
    char result[2048];
} DayinMessage;
