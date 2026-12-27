#pragma once
// Вместо файлового слоя движка (моды, образ диска): файлы отдаёт функция.
#include "base/bytes.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>
namespace gt3r {
class Vfs : public std::enable_shared_from_this<Vfs> {
public:
    using Reader = std::function<std::optional<Bytes>(const std::string&)>;
    explicit Vfs(Reader r) : read_(std::move(r)) {}
    bool exists(const std::string& p) const { return read_(p).has_value(); }
    std::optional<Bytes> read(const std::string& p) const { return read_(p); }
    std::vector<std::string> list_dir(const std::string&) const { return {}; }
private:
    Reader read_;
};
}
