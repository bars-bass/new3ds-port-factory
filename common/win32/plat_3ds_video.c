// Ролики-видео на верхнем экране: MPEG-1 с несколькими звуковыми дорожками, готовит ports/asterix-xxl2/vid.py. Игра в это время стоит.
// Разбор делает pl_mpeg (common/third, лицензия MIT), кадр кладётся прямо в буфер экрана: он лежит на боку, столбцами по 240 точек снизу вверх, байты B G R.
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PLM_NO_STDIO_GUARD
#define PL_MPEG_IMPLEMENTATION
#include "../third/pl_mpeg.h"
void plat_log(const char*, ...); int plat_alive(void); extern u64 plat_nap; void* gfx_film(int on); void film_snap(const char* n); int vid_auto;      // для проверки: показать столько секунд и сделать снимок; 0 – весь ролик
#define NB 6
#define CL(v) ((v) < 0 ? 0 : (v) > 255 ? 255 : (v))
static void blit(plm_frame_t* f, u8* fb) {
  int w = f->width > 400 ? 400 : f->width, h = f->height > 240 ? 240 : f->height, x0 = (400 - w) / 2, y0 = (240 - h) / 2, ys = f->y.width, cs = f->cb.width;
  for (int x = 0; x < w; x += 2) { u8 *a = fb + ((x0 + x) * 240 + 239 - y0) * 3, *b = a + 720; const u8 *y = f->y.data + x, *cb = f->cb.data + x / 2, *cr = f->cr.data + x / 2;
    for (int j = 0; j < h; j += 2, y += ys * 2, cb += cs, cr += cs, a -= 6, b -= 6) { int u = *cb - 128, v = *cr - 128, r = v * 104597 >> 16, g = (u * 25674 + v * 53278) >> 16, bl = u * 132201 >> 16;
#define PX(p, q) { int l = ((q) - 16) * 76309 >> 16, t; t = l + bl; (p)[0] = CL(t); t = l - g; (p)[1] = CL(t); t = l + r; (p)[2] = CL(t); }
      PX(a, y[0]) PX(b, y[1]) PX(a - 3, y[ys]) PX(b - 3, y[ys + 1]) } } }
int plat_video(const char* path, int track) {             // 1 – показан или пропущен кнопкой, 0 – файла нет
  FILE* f = fopen(path, "rb"); if (!f) { plat_log("видео: нет %s", path); return 0; } setvbuf(f, 0, _IOFBF, 64 << 10); plm_t* p = plm_create_with_file(f, 1); if (!p || !plm_has_headers(p) && !plm_probe(p, 1 << 20)) { plat_log("видео: не читается %s", path); if (p) plm_destroy(p); return 0; }
  int na = plm_get_num_audio_streams(p), rate = 0; plm_set_loop(p, 0); if (na) { plm_set_audio_stream(p, track < na ? track : 0); plm_set_audio_enabled(p, 1); rate = plm_get_samplerate(p); } else plm_set_audio_enabled(p, 0);
  void* own = gfx_film(1); bool d3 = gfxIs3D(), wd = gfxIsWide(); GSPGPU_FramebufferFormat of = gfxGetScreenFormat(GFX_TOP); gfxSetWide(false); gfxSet3D(false); gfxSetScreenFormat(GFX_TOP, GSP_BGR8_OES); int live = rate && R_SUCCEEDED(ndspInit()); static ndspWaveBuf wb[NB]; s16* pcm = live ? linearAlloc(NB * 4 * PLM_AUDIO_SAMPLES_PER_FRAME * 2) : 0; if (!pcm && live) { ndspExit(); live = 0; }
  if (live) { ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspChnReset(1); ndspChnSetInterp(1, NDSP_INTERP_LINEAR); ndspChnSetRate(1, rate); ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16); float mx[12] = {1, 1}; ndspChnSetMix(1, mx); ndspChnSetPaused(1, true); memset(wb, 0, sizeof wb); for (int i = 0; i < NB; i++) { wb[i].data_vaddr = pcm + i * 4 * PLM_AUDIO_SAMPLES_PER_FRAME; wb[i].status = NDSP_WBUF_DONE; } }
  for (int i = 0; i < 2; i++) { memset(gfxGetFramebuffer(GFX_TOP, GFX_LEFT, 0, 0), 0, 400 * 240 * 3); gfxFlushBuffers(); gfxScreenSwapBuffers(GFX_TOP, false); gspWaitForVBlank(); }
  double fps = plm_get_framerate(p); u32 n = 0, shown = 0, late = 0, nx = 0; int aend = !live, skip = 0; u64 dec = 0, worst = 0, T = 0, np = plat_nap; plm_frame_t* fr = 0; if (fps < 1) fps = 25;
  while (plat_alive()) {
    for (; !aend && wb[nx].status == NDSP_WBUF_DONE; nx = (nx + 1) % NB) { s16* o = (s16*)wb[nx].data_vaddr; u32 k = 0; for (int c = 0; c < 4; c++) { plm_samples_t* s = plm_decode_audio(p); if (!s) { aend = 1; break; } for (u32 i = 0; i < s->count; i++) { int v = (int)(s->interleaved[i * 2] * 32767.f); *o++ = v > 32767 ? 32767 : v < -32768 ? -32768 : v; } k += s->count; }
      if (!k) break; wb[nx].nsamples = k; DSP_FlushDataCache(wb[nx].data_vaddr, k * 2); ndspChnWaveBufAdd(1, &wb[nx]); }
    if (!T) { T = svcGetSystemTick(); if (live) ndspChnSetPaused(1, false); } if (np != plat_nap) { T += plat_nap - np; np = plat_nap; }      // ролик стоял вместе с консолью
    hidScanInput(); double t = (double)(svcGetSystemTick() - T) / SYSCLOCK_ARM11; if (t > .5 && hidKeysDown() & (KEY_START | KEY_A | KEY_B | KEY_TOUCH)) { skip = 1; break; } if (vid_auto && t > vid_auto) { static int k; char nm[24]; snprintf(nm, sizeof nm, "vid_%02d", k++); film_snap(nm); break; }
    if (t < n / fps) { svcSleepThread(2000000); continue; }
    u64 a = svcGetSystemTick(); fr = plm_decode_video(p); if (!fr) break; n++; int old = t > (n + 1) / fps; if (old) late++; else { blit(fr, gfxGetFramebuffer(GFX_TOP, GFX_LEFT, 0, 0)); gfxFlushBuffers(); gfxScreenSwapBuffers(GFX_TOP, false); shown++; }      // отстали больше чем на кадр – разобрать, но не показывать
    a = svcGetSystemTick() - a; dec += a; if (a > worst) worst = a; }
  float q = SYSCLOCK_ARM11 / 1000.f; plat_log("видео %s: кадров %lu, показано %lu, пропущено %lu%s; дорожка %d из %d, %d Гц; на кадр %.1f мс, худший %.1f", strrchr(path, '/') + 1, (unsigned long)n, (unsigned long)shown, (unsigned long)late, skip ? ", прервано кнопкой" : "", track, na, rate, n ? dec / q / n : 0, worst / q);
  if (live) { ndspChnWaveBufClear(1); ndspChnReset(1); ndspExit(); } if (pcm) linearFree(pcm); plm_destroy(p);
  gfxSetScreenFormat(GFX_TOP, of); for (int i = 0; i < 2; i++) { u16 w, h; u8* b = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &h, &w); memset(b, 0, 400 * 240 * gspGetBytesPerPixel(of)); gfxFlushBuffers(); gfxScreenSwapBuffers(GFX_TOP, false); gspWaitForVBlank(); } if (own) gfx_film(0); else { gfxSet3D(d3); gfxSetWide(wd); } hidScanInput(); return 1; }
