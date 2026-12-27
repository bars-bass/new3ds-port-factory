#pragma once
// Распаковка deflate за один вызов вместо zlib, только для проверочной сборки на ПК. На 3DS берётся libz из portlibs.
typedef unsigned char Bytef; typedef unsigned int uInt; typedef unsigned long uLong; typedef unsigned long uLongf;
struct z_stream { const Bytef* next_in; uInt avail_in; Bytef* next_out; uInt avail_out; int bits; const Bytef* in0; uInt in_size; uLong total_out; uInt done; };
enum { Z_OK = 0, Z_STREAM_END = 1, Z_BUF_ERROR = -5, Z_DATA_ERROR = -3, Z_SYNC_FLUSH = 2, Z_FINISH = 4, MAX_WBITS = 15 };
int inflateInit2(z_stream*, int bits);
int inflate(z_stream*, int flush);
int inflateEnd(z_stream*);
inline uLong compressBound(uLong n) { return n + (n / 65535 + 1) * 5 + 16; }
uLong crc32(uLong crc, const Bytef* p, uInt n);
int compress2(Bytef* out, uLongf* out_size, const Bytef* in, uLong n, int level); // без сжатия: блоки «как есть»
// Запись архивов модов не нужна: deflate всегда отказывает.
enum { Z_NO_FLUSH = 0, Z_BEST_COMPRESSION = 9, Z_DEFLATED = 8, Z_DEFAULT_STRATEGY = 0 };
inline int deflateInit2(z_stream*, int, int, int, int, int) { return Z_DATA_ERROR; }
inline int deflate(z_stream*, int) { return Z_DATA_ERROR; }
inline int deflateEnd(z_stream*) { return Z_OK; }
