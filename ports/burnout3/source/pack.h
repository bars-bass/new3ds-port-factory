#pragma once
#include <stdio.h>
typedef struct pk pk_t;
int pk_may(const char *path); long pk_size(const char *path); pk_t *pk_open(const char *path); int pk_read(void *, char *, int); fpos_t pk_seek(void *, fpos_t, int); int pk_close(void *); FILE *pk_file(const char *path);
extern unsigned long pk_stat[4];
