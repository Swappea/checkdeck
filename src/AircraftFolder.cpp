#include "AircraftFolder.h"
#include "Files.h"

#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

namespace {
std::string stemOf(const std::string &acf) { return fs::u8path(acf).stem().u8string(); }
}

std::vector<std::string> aircraftIn(const Aircraft &a) {
    std::vector<std::string> all;
    std::error_code ec;
    for (fs::directory_iterator i(a.folder, ec), end; !ec && i != end; i.increment(ec))
        if (i->path().extension() == ".acf" && nameOf(i->path()) != a.acf && !nameOf(i->path()).empty()) all.push_back(nameOf(i->path()));
    std::sort(all.begin(), all.end());
    all.insert(all.begin(), a.acf);
    return all;
}

std::vector<std::string> liveriesIn(const fs::path &folder) {
    std::vector<std::string> all;
    std::error_code ec, not_one;
    for (fs::directory_iterator i(folder / "liveries", ec), end; !ec && i != end; i.increment(ec)) {
        const std::string name = nameOf(i->path());
        if (i->is_directory(not_one) && !name.empty() && name[0] != '.' && std::none_of(name.begin(), name.end(), [](char c) { return (unsigned char)c < 0x20; })) all.push_back(name);
    }
    std::sort(all.begin(), all.end(), [](const std::string &a, const std::string &b) {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return std::tolower((unsigned char)x) < std::tolower((unsigned char)y); });
    });
    return all;
}

fs::path pictureOf(const fs::path &folder, const std::vector<std::string> &acfs, const std::string &livery) {
    std::error_code ec;
    for (const auto &a : acfs) {
        fs::path p = (livery.empty() ? folder : folder / "liveries" / fs::u8path(livery)) / fs::u8path(stemOf(a) + "_icon11_thumb.png");
        if (fs::is_regular_file(p, ec)) return p;
    }
    return {};
}

std::vector<fs::path> xchecklists(const Aircraft &a) {
    std::vector<fs::path> there;
    std::error_code ec;
    if (!a.acf.empty()) for (const auto &f : {a.folder / fs::u8path(stemOf(a.acf) + "_clist.txt"), a.folder / "clist.txt"})
        if (fs::is_regular_file(f, ec)) there.push_back(f);
    return there;
}

fs::path newBeside(const Aircraft &a) {
    std::error_code ec;
    int aircraft = 0;
    for (fs::directory_iterator i(a.folder, ec), end; !ec && i != end; i.increment(ec)) aircraft += i->path().extension() == ".acf";
    fs::path plain = a.folder / "checkdeck.txt";
    return aircraft == 1 && !fs::exists(plain, ec) ? plain : freeName(a.folder, stemOf(a.acf) + "_checkdeck");
}
