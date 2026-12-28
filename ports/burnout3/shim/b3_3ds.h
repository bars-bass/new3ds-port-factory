// подключается ко всем файлам порта раньше остальных: пути Vita ведут на карту 3DS
#pragma once
#define B3_3DS 1
#define __vita__ 1
#include <stdio.h>
#include <sys/stat.h>
#include <dirent.h>
FILE *b3_fopen(const char *, const char *); int b3_stat(const char *, struct stat *), b3_remove(const char *); DIR *b3_opendir(const char *);
#define fopen b3_fopen
#define remove b3_remove
#define opendir b3_opendir
// состояние переводчика – в памяти потока, +0x30 (первые 64 байта TLS свободны для программы)
#define b3_ctx_set(c) do { void *c_ = (void *)(c); __asm__ volatile("mrc p15, 0, r12, c13, c0, 3\n\tstr %0, [r12, #0x30]" :: "r"(c_) : "r12", "memory"); } while (0)
