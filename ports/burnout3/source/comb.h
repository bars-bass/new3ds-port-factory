#pragma once
int b3comb_add(const void *fsc); // новая настройка комбинаторов Xbox -> номер
void b3comb_reset(void), b3comb_flat(void), b3comb_object(int own_alpha); // сброс, просто цвет вершины, картинка * цвет
void b3comb_use(int id, float (*ck)[4]); // ck – 18 постоянных цветов
int b3comb_fogged(int id), b3comb_stages(int id); unsigned b3comb_atest(int id); int b3comb_unit(int id, int pica); // какую картинку игры ставить в гнездо PICA
int b3comb_second(int id);
