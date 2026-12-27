// Распаковщик deflate (RFC 1951) для ПК-сборки. Каждый вызов начинает поток заново: движок либо даёт сразу весь
// выход, либо (gzip.cpp) увеличивает буфер и продолжает – тогда уже готовые байты лежат перед next_out.
#include "zlib.h"
#include <cstring>
namespace {
struct In { const Bytef* p; const Bytef* end; unsigned long long bits = 0; int n = 0; bool bad = false;
    unsigned get(int k) { while (n < k) { if (p >= end) { bad = true; return 0; } bits |= (unsigned long long)*p++ << n; n += 8; } unsigned v = unsigned(bits & ((1ull << k) - 1)); bits >>= k; n -= k; return v; } };
struct Huff { unsigned short count[16], sym[320];
    void build(const unsigned char* len, int n) { std::memset(count, 0, sizeof count); for (int i = 0; i < n; ++i) ++count[len[i]]; count[0] = 0;
        unsigned short at[16]; at[1] = 0; for (int i = 1; i < 15; ++i) at[i + 1] = (unsigned short)(at[i] + count[i]); for (int i = 0; i < n; ++i) if (len[i]) sym[at[len[i]]++] = (unsigned short)i; }
    int read(In& s) const { int code = 0, first = 0, index = 0; for (int l = 1; l < 16; ++l) { code |= int(s.get(1)); if (s.bad) return -1; const int c = count[l]; if (code - c < first) return sym[index + code - first]; index += c; first = (first + c) << 1; code <<= 1; } return -1; } };
}
int inflateInit2(z_stream* z, int bits) { z->bits = bits; z->in0 = nullptr; return Z_OK; }
int inflateEnd(z_stream*) { return Z_OK; }
int inflate(z_stream* z, int) {
    static const unsigned short lb[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, le[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const unsigned short db[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577}, de[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    uInt& done = z->done; // байт уже отдано до этого вызова (продолжение после роста буфера)
    if (!z->in0) z->in0 = z->next_in, z->in_size = z->avail_in, done = 0;
    In s{z->in0, z->in0 + z->in_size};
    if (z->bits > 15) { if (z->in_size < 18 || s.p[0] != 31 || s.p[1] != 139) return Z_DATA_ERROR; const int f = s.p[3]; s.p += 10; if (f & 4) s.p += 2 + s.p[0] + 256 * s.p[1]; if (f & 8) while (*s.p++) {} if (f & 16) while (*s.p++) {} if (f & 2) s.p += 2; }
    else if (z->bits > 0) s.p += 2;
    Bytef *base = z->next_out - done, *o = base, *end = z->next_out + z->avail_out;
    auto stop = [&](int rc) { if (rc == Z_DATA_ERROR && o == end) rc = Z_BUF_ERROR; /* выход уже полон: zlib дальше не читает */ done = uInt(o - base); z->next_out = o; z->avail_out = uInt(end - o); return rc; };
    for (;;) {
        const unsigned last = s.get(1), type = s.get(2);
        if (s.bad) return stop(Z_BUF_ERROR);
        if (type == 0) { s.n = 0; s.bits = 0; if (s.end - s.p < 4) return stop(Z_BUF_ERROR); unsigned n = s.p[0] | s.p[1] << 8; s.p += 4; while (n--) { if (s.p >= s.end || o >= end) return stop(Z_BUF_ERROR); *o++ = *s.p++; } }
        else if (type == 3) return stop(Z_DATA_ERROR);
        else {
            Huff L, D; unsigned char len[320] = {};
            if (type == 1) { int i = 0; for (; i < 144; ++i) len[i] = 8; for (; i < 256; ++i) len[i] = 9; for (; i < 280; ++i) len[i] = 7; for (; i < 288; ++i) len[i] = 8; L.build(len, 288); std::memset(len, 5, 30); D.build(len, 30); }
            else { static const unsigned char ord[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15}; const int nl = int(s.get(5)) + 257, nd = int(s.get(5)) + 1, nc = int(s.get(4)) + 4;
                for (int i = 0; i < nc; ++i) len[ord[i]] = (unsigned char)s.get(3); Huff C; C.build(len, 19); std::memset(len, 0, sizeof len);
                for (int i = 0; i < nl + nd;) { const int v = C.read(s); if (v < 0) return stop(Z_DATA_ERROR); if (v < 16) { len[i++] = (unsigned char)v; continue; } int r; unsigned char x = 0; if (v == 16) { if (!i) return stop(Z_DATA_ERROR); x = len[i - 1]; r = 3 + int(s.get(2)); } else if (v == 17) r = 3 + int(s.get(3)); else r = 11 + int(s.get(7)); if (i + r > nl + nd) return stop(Z_DATA_ERROR); while (r--) len[i++] = x; }
                L.build(len, nl); D.build(len + nl, nd); }
            for (;;) { int v = L.read(s); if (v < 0) return stop(s.bad ? Z_BUF_ERROR : Z_DATA_ERROR); if (v == 256) break; if (v < 256) { if (o >= end) return stop(Z_BUF_ERROR); *o++ = (Bytef)v; continue; }
                v -= 257; if (v > 28) return stop(Z_DATA_ERROR); unsigned n = lb[v] + s.get(le[v]); const int d = D.read(s); if (d < 0 || d > 29) return stop(Z_DATA_ERROR); const unsigned dist = db[d] + s.get(de[d]);
                if (dist > (unsigned long long)(o - base)) return stop(Z_DATA_ERROR); while (n--) { if (o >= end) return stop(Z_BUF_ERROR); *o = o[-(long long)dist]; ++o; } }
        }
        if (last) return stop(s.bad ? Z_BUF_ERROR : Z_STREAM_END);
    }
}
uLong crc32(uLong crc, const Bytef* p, uInt n) {
    static uInt t[256];
    if (!t[1]) for (uInt i = 0; i < 256; ++i) { uInt c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; }
    if (!p) return 0;
    uInt c = ~uInt(crc);
    while (n--) c = t[(c ^ *p++) & 255] ^ (c >> 8);
    return uLong(~c);
}
int compress2(Bytef* out, uLongf* out_size, const Bytef* in, uLong n, int) {
    Bytef* o = out; *o++ = 0x78; *o++ = 0x01;
    uInt a = 1, b = 0;
    for (uLong k = 0; k < n; ++k) a = (a + in[k]) % 65521, b = (b + a) % 65521;
    do { const uInt m = n > 65535 ? 65535u : uInt(n); *o++ = n <= 65535; *o++ = Bytef(m); *o++ = Bytef(m >> 8); *o++ = Bytef(~m); *o++ = Bytef(~m >> 8); std::memcpy(o, in, m); o += m; in += m; n -= m; } while (n);
    *o++ = Bytef(b >> 8); *o++ = Bytef(b); *o++ = Bytef(a >> 8); *o++ = Bytef(a);
    *out_size = uLongf(o - out);
    return Z_OK;
}
