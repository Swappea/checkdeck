#include "Livery.h"

#include <algorithm>
#include <map>
#include <utility>

std::string linkOf(const Links &links, const std::vector<std::string> &acfs, const std::string &livery, const std::set<std::string> &usable) {
    for (const auto &acf : acfs) {
        const auto l = links.find({acf, livery});
        if (l != links.end() && usable.count(l->second)) return l->second;
    }
    return "";
}

void link(Links &links, const std::vector<std::string> &acfs, const std::string &livery, std::string file, const std::set<std::string> &usable) {
    if (acfs.empty()) return;
    for (const auto &acf : acfs) {             // what counted until now; one that only fits another aircraft of the folder stays there
        const auto l = links.find({acf, livery});
        if (l != links.end() && usable.count(l->second)) links.erase(l);
    }
    if (file.empty()) links.erase({acfs[0], livery});
    else links[{acfs[0], livery}] = std::move(file);
}

namespace {

bool upper(char c) { return c >= 'A' && c <= 'Z'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool letter(char c) { return upper(c) || (c >= 'a' && c <= 'z') || (unsigned char)c >= 0x80; }
char small(char c) { return upper(c) ? char(c + 32) : c; }

// EI-DCL, 9M-MNG, B-5940
bool registration(const std::string &w) {
    const auto dash = w.find('-');
    if (dash == std::string::npos || dash < 1 || dash > 2 || w.size() - dash < 3 || w.size() - dash > 6) return false;
    return std::all_of(w.begin(), w.end(), [](char c) { return c == '-' || upper(c) || digit(c); });
}

std::string withoutBrackets(const std::string &name) {
    std::string out;
    for (size_t i = 0; i < name.size(); ++i) {
        const bool opens = name[i] == '(' || name[i] == '[';
        const auto end = opens ? name.find_first_of(")]", i) : std::string::npos;       // some open with one kind and close with the other
        if (end == std::string::npos) out += name[i];
        else { out += ' '; i = end; }
    }
    return out;
}

const std::set<std::string> kNoAirline = {
    "air", "airline", "airlines", "airways", "lines", "aircraft", "airplane", "airbus", "boeing", "checklist", "copy",
    "and", "the", "for", "with", "not", "real", "livery", "liveries", "special", "new", "old", "retro", "historic", "standard", "default",
    "color", "colors", "colour", "colours", "clean", "dirty", "dirt", "worn", "very", "version", "plain", "black", "white", "blue",
    "low", "high", "res", "def", "neo", "ceo", "leap", "cfm", "iae", "sharklets", "fences", "house", "prototype", "years"};

// NOLINTNEXTLINE(readability-function-*): from before the limits
std::set<std::string> wordsOf(const std::string &name) {
    std::string text = withoutBrackets(name) + " ", part, word;
    for (const char *by : {" by ", " By "}) if (const auto at = text.find(by); at != std::string::npos) text.replace(at, std::string::npos, " ");
    std::set<std::string> out;
    for (char c : text) {
        if (c != ' ' && c != '_') { part += c; continue; }
        if (!registration(part)) {
            part += ' ';
            bool number = false;               // N3737C, 8K and 737 are no words, but Jet2 is
            for (char p : part) {
                if (letter(p) && !number) { word += small(p); continue; }
                if (digit(p) && !number) { number = true; continue; }
                if (letter(p)) { word.clear(); continue; }
                if (digit(p)) continue;
                if (word.size() >= 3 && !kNoAirline.count(word)) out.insert(word);
                word.clear();
                number = false;
            }
        }
        part.clear();
    }
    return out;
}

} // namespace

std::set<std::string> alike(const std::vector<std::string> &these, const std::vector<std::string> &all) {
    std::map<std::string, size_t> often;
    std::set<std::string> wanted, out;
    for (const auto &n : all) for (const auto &w : wordsOf(n)) ++often[w];
    for (const auto &n : these) for (const auto &w : wordsOf(n)) if (often[w] < 4 || often[w] * 2 < all.size()) wanted.insert(w);
    for (const auto &n : all) for (const auto &w : wordsOf(n)) if (wanted.count(w)) { out.insert(n); break; }
    return out;
}
