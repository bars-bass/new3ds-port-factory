#pragma once
// Замена SDL3 для сборки без графики: только файлы, журнал и часы, которые зовут base/ и disc/ движка.
// Реализация в shim/sdl_min.cpp. Файл с подписью GT4SPARS читается как целый образ диска (см. там же).
#include <cstddef>
#include <cstdint>
#define SDLCALL
typedef int64_t Sint64; typedef uint64_t Uint64; typedef uint32_t Uint32; typedef int64_t SDL_Time;
struct SDL_IOStream;
enum SDL_IOWhence { SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR, SDL_IO_SEEK_END };
enum SDL_PathType { SDL_PATHTYPE_NONE, SDL_PATHTYPE_FILE, SDL_PATHTYPE_DIRECTORY, SDL_PATHTYPE_OTHER };
struct SDL_PathInfo { SDL_PathType type; Uint64 size; SDL_Time create_time, modify_time, access_time; };
enum SDL_EnumerationResult { SDL_ENUM_CONTINUE, SDL_ENUM_SUCCESS, SDL_ENUM_FAILURE };
typedef SDL_EnumerationResult (*SDL_EnumerateDirectoryCallback)(void*, const char* dir, const char* name);
enum SDL_LogPriority { SDL_LOG_PRIORITY_INVALID, SDL_LOG_PRIORITY_TRACE, SDL_LOG_PRIORITY_VERBOSE, SDL_LOG_PRIORITY_DEBUG,
    SDL_LOG_PRIORITY_INFO, SDL_LOG_PRIORITY_WARN, SDL_LOG_PRIORITY_ERROR, SDL_LOG_PRIORITY_CRITICAL };
enum { SDL_LOG_CATEGORY_APPLICATION };
SDL_IOStream* SDL_IOFromFile(const char* path, const char* mode);
Sint64 SDL_GetIOSize(SDL_IOStream*);
Sint64 SDL_SeekIO(SDL_IOStream*, Sint64, SDL_IOWhence);
size_t SDL_ReadIO(SDL_IOStream*, void*, size_t);
size_t SDL_WriteIO(SDL_IOStream*, const void*, size_t);
bool SDL_CloseIO(SDL_IOStream*);
void* SDL_LoadFile(const char* path, size_t* size);
bool SDL_SaveFile(const char* path, const void*, size_t);
void SDL_free(void*);
bool SDL_GetPathInfo(const char*, SDL_PathInfo*);
bool SDL_EnumerateDirectory(const char*, SDL_EnumerateDirectoryCallback, void*);
bool SDL_CreateDirectory(const char*);
bool SDL_RemovePath(const char*);
bool SDL_RenamePath(const char*, const char*);
bool SDL_CopyFile(const char*, const char*);
const char* SDL_GetError();
void SDL_LogMessage(int, SDL_LogPriority, const char*, ...);
Uint64 SDL_GetTicks();
Uint64 SDL_GetTicksNS();
Uint64 SDL_GetPerformanceCounter();
// Только имена: заголовки базы машин тянут за собой описание видеокарты, но ничего из неё не зовут.
struct SDL_Window; struct SDL_Renderer; struct SDL_Texture; struct SDL_Surface; struct SDL_GPUDevice; struct SDL_GPUBuffer; struct SDL_GPUFence;
struct SDL_GPUGraphicsPipeline; struct SDL_GPUComputePipeline; struct SDL_GPURenderState; struct SDL_GPUSampler; struct SDL_GPUShader; struct SDL_GPUTexture;
struct SDL_GPUCommandBuffer; struct SDL_GPURenderPass; struct SDL_GPUComputePass; struct SDL_GPUCopyPass; struct SDL_GPUTransferBuffer;
typedef uint8_t Uint8; typedef int32_t Sint32; typedef uint16_t Uint16; typedef Uint32 SDL_GPUBufferUsageFlags; typedef Uint32 SDL_GPUTextureUsageFlags; typedef Uint32 SDL_GPUShaderFormat;
enum SDL_GPUSampleCount { SDL_GPU_SAMPLECOUNT_1, SDL_GPU_SAMPLECOUNT_2, SDL_GPU_SAMPLECOUNT_4, SDL_GPU_SAMPLECOUNT_8 };
enum SDL_GPUTextureFormat { SDL_GPU_TEXTUREFORMAT_INVALID, SDL_GPU_TEXTUREFORMAT_D16_UNORM, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM };
enum SDL_TextureAccess { SDL_TEXTUREACCESS_STATIC, SDL_TEXTUREACCESS_STREAMING, SDL_TEXTUREACCESS_TARGET };
struct SDL_Rect { int x, y, w, h; }; struct SDL_FRect { float x, y, w, h; }; struct SDL_FPoint { float x, y; }; struct SDL_FColor { float r, g, b, a; }; struct SDL_Color { Uint8 r, g, b, a; };
struct SDL_Vertex { SDL_FPoint position; SDL_FColor color; SDL_FPoint tex_coord; };
const char* SDL_GetGPUDeviceDriver(SDL_GPUDevice*); // только объявление: зовёт его одна встроенная функция, которая здесь не нужна
struct SDL_DialogFileFilter { const char* name; const char* pattern; };
union SDL_Event; // только для объявлений (engine race/camera_rig.h)
