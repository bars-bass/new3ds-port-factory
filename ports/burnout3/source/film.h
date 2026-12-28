#pragma once
typedef struct { void *data; unsigned short W, H, w, h, sw, sh; } b3film_t; // кадр ETC1: квадрат W×H, картинка w×h в его верхнем левом углу, исходник sw×sh
void b3_film_drop(void *data); // освободить, когда видеочип дочитает
