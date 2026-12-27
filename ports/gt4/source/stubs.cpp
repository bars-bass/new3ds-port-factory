// Части движка, которых в сборке без графики нет: образы CHD и сжатие zstd (нужно только паузе с сохранением).
#include "base/zstd.h"
#include "disc/chd_image.h"
namespace gt3r {
bool ChdImage::is_chd(Reader&) { return false; }
std::unique_ptr<ChdImage> ChdImage::open(std::unique_ptr<File>) { throw FormatError("CHD is not supported here"); }
ChdImage::~ChdImage() = default;
void ChdImage::read_at(u64, void*, size_t) { throw FormatError("CHD is not supported here"); }
Bytes inflate_zstd(ByteSpan, size_t) { throw FormatError("zstd is not supported here"); }
Bytes deflate_zstd(ByteSpan, int) { throw FormatError("zstd is not supported here"); }
}
#ifndef __3DS__ // проверка по записям PS2 тянет слой модов
#include "platform/ios_files.h"
#include "render/mod_shader_source.h"
namespace gt3r {
bool platform::restore_folder_access(IniDocument&, const char*, const char*, const std::string&) { return false; }
bool render::mod_shader_param_name_ok(std::string_view) { return false; }
}
#endif
// Доля крена у камеры, которую ставит сам игрок: у нас таких камер нет, крен остаётся как есть.
#include "race/camera_rig.h"
namespace gt3r::race { render::Vec3 roll_share_up(const render::Vec3&, const render::Vec3& u, float) { return u; } }
