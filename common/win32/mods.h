// Моды: подмена файлов игры. Всё выключено, пока игрок не включит сам.
#pragma once
#include "rt.h"
#define MODS 48
enum { PB_B = 1, PB_A = 2, PB_Y = 4, PB_X = 8 };          // кнопки на уровне, как их видит игра (Pad.b); соответствие – K_ в plat_3ds.c
void wide_hook(void); int wide_2d(void);                    // широкий экран (cheats.c)
int game_info(int* v); int mods_voice(void);               // пять чисел для нижнего экрана; стоят ли русские голоса
int kal_open(char* out, int n, const char* rel); extern int kal_lang; int kal_lines(char (*l)[96]); void kal_lang_set(int v);      // XXL 2 (kal2.c): язык текста 1 – русский, 0 – как на диске; строки сведений для нижнего экрана
int pad_play(void);                                        // 1 – идёт уровень, 0 – меню, пауза, загрузка: у них разная раскладка
typedef struct { char id[48], name[96], about[200], group[64]; int on, dlc, always, mem; } Mod;      // dlc – отдельная кампания, always – не закрыт замком
extern Mod mod_[MODS]; extern int mod_n; extern char rt_mods[256], rt_mods_rom[256];
void mods_load(void);                                      // прочитать папку rt_mods (и rt_mods_rom, если есть) и список включённых
int mods_path(char* out, int n, const char* id, const char* rel);      // путь к файлу внутри папки мода (SD, затем RomFS)
int mods_find(char* out, int n, const char* rel);          // путь к файлу из включённого мода; 0 – брать оригинал
int mods_rows(int* first);                                 // строки меню: номер первого мода строки; моды одной группы стоят в одной строке
int mods_cur(int first);                                   // что выбрано в строке: номер мода или -1 – как в оригинале
void mods_next(int first);                                 // переключить строку: оригинал -> мод -> ... -> оригинал, сразу сохраняет
extern int mods_own;                                       // 1 – показывать и встроенные моды (cheats.c), их имена начинаются с «+»
void cheats_list(void); void cheats_hook(void); void cheats_tick(Ctx*);
void mods_reset(void);                                     // выключить всё, что видно в меню
// Дополнения открываются после финала. Признак лежит в mods/open.txt; кампания выбирается только при запуске, у неё свои файлы и своя папка сохранений.
int mods_mem(void);                                        // сколько МБ просит игре выбранная кампания (mem= в mod.txt), 0 – как обычно. Такая кампания идёт в бережливом режиме: текстуры 16 бит, запасник RenderWare 2 МБ
extern int mods_open; extern char mods_camp[48];           // 1 – сюжет пройден; имя выбранной кампании, пусто – основная игра
int mods_active(int i);                                    // действует ли мод сейчас: включён и не закрыт замком
int mods_camps(int* r);                                    // номера установленных кампаний; под замком их нет
int mods_locked(void);                                     // сколько модов закрыто замком
void mods_save(void);                                      // приготовить место для сохранений выбранной кампании; звать после выбора, до запуска игры
int mods_campaign(const char* id);                         // выбрать кампанию до запуска игры; 0 – такой нет или закрыта
void mods_finish(void); void mods_watch(void);             // записать, что сюжет пройден; посмотреть, не пройден ли он, по памяти игры (dlc.c)
// Кампания внутри игры (dlc.c): главы, их места и события. kal_ – обращение к объектам игры: группа, класс, номер; вызов метода по адресу.
u32 kal_obj(u32 grp, u32 id, u32 n); u32 kal_call(Ctx* c, u32 self, u32 va, int n, u32 a, u32 b); void dlc_init(void); void dlc_tick(Ctx* c, int lv, u32 gm);
extern char dlc_note[3][96]; extern int dlc_noted;         // строки для нижнего экрана; dlc_noted – они изменились
extern void (*dlc_shot)(const char* n); extern int (*dlc_film)(int n);                             // показать ролик NN.film; на ПК показа нет
#include <stdio.h>
FILE* save_open(const char* path, const char* old); int save_done(FILE* f, const char* path, int changed); void save_fix(void); extern int save_cut;      // save.c
