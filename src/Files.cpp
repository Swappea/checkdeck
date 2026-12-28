#include "Files.h"

#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

std::string slurp(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream o;
    o << f.rdbuf();
    return o.str();
}

std::string nameOf(const fs::path &p) {
    try { return p.filename().u8string(); } catch (const std::exception &) { return ""; }
}

std::string shortPath(const fs::path &root, const fs::path &p) {
    const std::string full = p.generic_u8string(), start = root.generic_u8string();
    return full.compare(0, start.size(), start) == 0 ? full.substr(start.size()) : full;
}

std::string fileUrl(const fs::path &p) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out = "file:///";
    for (unsigned char c : p.generic_u8string()) {
        if (std::isalnum(c) || std::strchr("/:-_.~", c)) out += char(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

std::error_code writeWhole(const fs::path &to, const std::string &text) {
    std::error_code ec, none;
    const fs::path real = fs::is_symlink(to, none) ? fs::canonical(to, ec) : to;      // the file itself, not the link to it
    const fs::file_status had = fs::status(real, none);
    if (fs::exists(had) && (had.permissions() & fs::perms::owner_write) == fs::perms::none) ec = std::make_error_code(std::errc::permission_denied);
    if (ec) return ec;
    fs::path half = real;
    half += ".checkdeck-new";
    std::ofstream f(half, std::ios::binary | std::ios::trunc);
    f << text;
    f.close();
    if (!f) ec = std::make_error_code(std::errc::io_error);
    else if (fs::exists(had)) fs::permissions(half, had.permissions(), none);
    if (!ec) fs::rename(half, real, ec);
    if (ec) fs::remove(half, none);
    return ec;
}

fs::path freeName(const fs::path &folder, const std::string &stem) {
    std::error_code ec;
    fs::path to = folder / fs::u8path(stem + ".txt");
    for (int n = 2; fs::exists(to, ec); ++n) to = folder / fs::u8path(stem + "_" + std::to_string(n) + ".txt");
    return to;
}
