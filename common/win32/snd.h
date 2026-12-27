// Смеситель DirectSound: одинаковый на ПК и на 3DS. Частота равна собственной частоте звукового чипа 3DS.
#pragma once
#include "rt.h"
#define SND_RATE 32728
#define SND_N 320                                          // отсчётов за раз, около 10 мс
extern volatile u64 snd_time; void snd_mix(s16* out); void snd_tick(void); void snd_test(void);
extern s16* snd_cap; extern u32 snd_capn, snd_capmax;
