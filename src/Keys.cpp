#include "Keys.h"
#include "Phone.h"

#include <algorithm>
#include <cctype>
#include <random>
#include <sstream>

namespace {
constexpr char kDigits[] = "0123456789abcdef";

bool isKey(const std::string &s) { return s.size() == 32 && s.find_first_not_of(kDigits) == std::string::npos; }
bool isCode(const std::string &s) {
    return s.size() == 9 && s[4] == '-' && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) || c == '-'; });
}
std::string newKey() {
    std::random_device chance;
    std::string s;
    for (int i = 0; i < 32; ++i) s += kDigits[chance() & 15];
    return s;
}
}

void Keys::read(const std::string &text) {
    std::istringstream had(text);
    key_.clear();
    code_.clear();
    had >> key_ >> code_;
    if (isKey(key_) && isCode(code_)) return;
    if (!isCode(code_)) code_ = ::newCode();
    if (!isKey(key_)) key_ = newKey();
    save();                 // or they are new ones next time
}

bool Keys::newCode() {
    code_ = ::newCode();
    return saved_ = save();
}
