// Замена SDL3 без графики. Главное здесь – чтение образа:
//  * обычный файл читается как есть;
//  * «разреженный образ» (подпись GT4SPARS) притворяется целым диском, но хранит только нужные блоки по 64 КБ.
//    Полный образ больше 4 ГБ, на карту с FAT32 он одним файлом не ложится. Делает его GT4_TRACE + pack.py.
#include "SDL3/SDL.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>
#ifdef _WIN32
#define seek64 _fseeki64
#define tell64 _ftelli64
#else
#define seek64 fseeko
#define tell64 ftello
#endif

static constexpr uint32_t kBlock = 65536;
struct SDL_IOStream {
    FILE* f = nullptr;
    uint64_t size = 0, pos = 0;
    std::vector<uint32_t> map;   // разреженный образ: номер блока в файле + 1, 0 – блока нет
    uint32_t data = 0;           // где начинаются блоки
    std::vector<uint8_t> used;   // GT4_TRACE: какие блоки читали
    std::string trace;
};
static std::string g_error;
int g_missing_blocks = 0;        // сколько раз просили блок, которого в разреженном образе нет

SDL_IOStream* SDL_IOFromFile(const char* path, const char* mode) {
    FILE* f = fopen(path, mode);
    if (!f) { g_error = std::string("cannot open ") + path; return nullptr; }
    auto* io = new SDL_IOStream;
    io->f = f;
    if (mode[0] != 'r') return io;
    setvbuf(f, nullptr, _IONBF, 0);
    seek64(f, 0, SEEK_END); io->size = uint64_t(tell64(f)); seek64(f, 0, SEEK_SET);
    struct { char magic[8]; uint64_t size; uint32_t block, count; } h;
    if (io->size > sizeof h && fread(&h, sizeof h, 1, f) == 1 && !memcmp(h.magic, "GT4SPARS", 8) && h.block == kBlock) {
        io->map.resize(size_t((h.size + kBlock - 1) / kBlock));
        if (fread(io->map.data(), 4, io->map.size(), f) != io->map.size()) { fclose(f); delete io; g_error = "bad sparse image"; return nullptr; }
        io->data = uint32_t((sizeof h + io->map.size() * 4 + 511) / 512 * 512);
        io->size = h.size;
    }
#ifndef __3DS__
    if (const char* t = getenv("GT4_TRACE"); t && io->map.empty() && io->size > (1u << 30)) io->trace = t, io->used.resize(size_t((io->size + kBlock - 1) / kBlock));
#endif
    seek64(f, 0, SEEK_SET);
    return io;
}
Sint64 SDL_GetIOSize(SDL_IOStream* io) { return Sint64(io->size); }
Sint64 SDL_SeekIO(SDL_IOStream* io, Sint64 at, SDL_IOWhence) { io->pos = uint64_t(at); return at; }
size_t SDL_ReadIO(SDL_IOStream* io, void* out, size_t n) {
    if (io->pos >= io->size) return 0;
    if (n > io->size - io->pos) n = size_t(io->size - io->pos);
    if (!n) return 0;
    if (!io->used.empty()) for (uint64_t b = io->pos / kBlock; b <= (io->pos + n - 1) / kBlock; ++b) io->used[size_t(b)] = 1;
    size_t got = 0;
    if (io->map.empty()) {
        seek64(io->f, Sint64(io->pos), SEEK_SET);
        got = fread(out, 1, n, io->f);
    } else while (got < n) {
        // Подряд лежащие блоки читаем одним куском: на SD мелкие чтения дорогие.
        const size_t b = size_t((io->pos + got) / kBlock), in = size_t((io->pos + got) % kBlock);
        const uint32_t at = io->map[b];
        size_t run = kBlock - in;
        if (!at) { ++g_missing_blocks; g_error = "block not in the sparse image"; return got; }
        for (size_t k = 1; run < n - got && b + k < io->map.size() && io->map[b + k] == at + k; ++k) run += kBlock;
        if (run > n - got) run = n - got;
        seek64(io->f, Sint64(io->data) + Sint64(at - 1) * kBlock + Sint64(in), SEEK_SET);
        if (fread(static_cast<uint8_t*>(out) + got, 1, run, io->f) != run) break;
        got += run;
    }
    io->pos += got;
    return got;
}
size_t SDL_WriteIO(SDL_IOStream* io, const void* p, size_t n) { return fwrite(p, 1, n, io->f); }
bool SDL_CloseIO(SDL_IOStream* io) {
    if (!io->trace.empty())
        if (FILE* t = fopen(io->trace.c_str(), "wb")) { fwrite(io->used.data(), 1, io->used.size(), t); fclose(t); }
    const bool ok = fclose(io->f) == 0;
    delete io;
    return ok;
}
void* SDL_LoadFile(const char* path, size_t* size) {
    SDL_IOStream* io = SDL_IOFromFile(path, "rb");
    if (!io) return nullptr;
    void* p = malloc(size_t(io->size) + 1);
    *size = p ? SDL_ReadIO(io, p, size_t(io->size)) : 0;
    SDL_CloseIO(io);
    return p;
}
bool SDL_SaveFile(const char* path, const void* p, size_t n) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    const bool ok = fwrite(p, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}
void SDL_free(void* p) { free(p); }
bool SDL_GetPathInfo(const char* path, SDL_PathInfo* out) {
    struct stat st;
    if (stat(path, &st) != 0) return false;
    if (out) *out = {(st.st_mode & S_IFMT) == S_IFDIR ? SDL_PATHTYPE_DIRECTORY : SDL_PATHTYPE_FILE, Uint64(st.st_size), 0, SDL_Time(st.st_mtime) * 1000000000, 0};
    return true;
}
// Моды, сохранения и папки пользователя в этой сборке не нужны.
bool SDL_EnumerateDirectory(const char*, SDL_EnumerateDirectoryCallback, void*) { return true; }
bool SDL_CreateDirectory(const char*) { return false; }
bool SDL_RemovePath(const char*) { return false; }
bool SDL_RenamePath(const char*, const char*) { return false; }
bool SDL_CopyFile(const char*, const char*) { return false; }
const char* SDL_GetError() { return g_error.c_str(); }
void SDL_LogMessage(int, SDL_LogPriority p, const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    fprintf(stderr, "[%d] ", int(p)); vfprintf(stderr, fmt, a); fputc('\n', stderr);
    va_end(a);
}
Uint64 SDL_GetTicksNS() { return Uint64(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
Uint64 SDL_GetTicks() { return SDL_GetTicksNS() / 1000000; }
Uint64 SDL_GetPerformanceCounter() { return SDL_GetTicksNS(); }
