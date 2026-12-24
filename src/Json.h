// A small JSON reader: enough for a checklist file, nothing more.
#pragma once
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    double number = 0;  // also 0/1 for Bool
    std::string text;
    std::vector<Json> list;
    std::vector<std::pair<std::string, Json>> fields;

    const Json &operator[](const char *key) const {
        static const Json none;
        for (const auto &f : fields) if (f.first == key) return f.second;
        return none;
    }
    std::string str() const { return kind == String ? text : std::string(); }
    bool has(const char *key) const { return (*this)[key].kind != Null; }
};

class JsonReader {
public:
    static bool parse(const std::string &s, Json &out, std::string &error) {
        JsonReader r(s);
        r.space();
        if (!r.value(out, 0)) { error = r.why(); return false; }
        r.space();
        if (r.p_ != r.end_) { r.error_ = "something after the end"; error = r.why(); return false; }
        return true;
    }

private:
    explicit JsonReader(const std::string &s) : begin_(s.data()), p_(s.data()), end_(s.data() + s.size()) {
        if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) p_ += 3;
    }
    std::string why() const {
        int line = 1;
        for (const char *q = begin_; q < p_ && q < end_; ++q) line += *q == '\n';
        return error_ + " on line " + std::to_string(line);
    }
    bool fail(const char *m) { error_ = m; return false; }
    void space() { while (p_ < end_ && (*p_ == ' ' || *p_ == '\n' || *p_ == '\r' || *p_ == '\t')) ++p_; }
    bool word(const char *w) {
        const size_t n = std::strlen(w);
        if (size_t(end_ - p_) < n || std::strncmp(p_, w, n) != 0) return fail("not a JSON value");
        p_ += n;
        return true;
    }
    bool value(Json &v, int depth) {
        if (depth > 32) return fail("nested too deep");
        if (p_ >= end_) return fail("the file ends too early");
        switch (*p_) {
        case '{': return object(v, depth);
        case '[': return array(v, depth);
        case '"': v.kind = Json::String; return string(v.text);
        case 't': v.kind = Json::Bool; v.number = 1; return word("true");
        case 'f': v.kind = Json::Bool; return word("false");
        case 'n': return word("null");
        }
        std::string n;
        while (p_ < end_ && *p_ && std::strchr("+-.0123456789eE", *p_)) n += *p_++;
        char *stop = nullptr;
        v.kind = Json::Number;
        v.number = std::strtod(n.c_str(), &stop);
        return (!n.empty() && *stop == 0) || fail("not a JSON value");
    }
    bool array(Json &v, int depth) {
        v.kind = Json::Array;
        ++p_; space();
        if (p_ < end_ && *p_ == ']') { ++p_; return true; }
        while (true) {
            v.list.emplace_back();
            space();
            if (!value(v.list.back(), depth + 1)) return false;
            space();
            if (p_ < end_ && *p_ == ',') { ++p_; continue; }
            if (p_ < end_ && *p_ == ']') { ++p_; return true; }
            return fail("expected , or ]");
        }
    }
    bool object(Json &v, int depth) {
        v.kind = Json::Object;
        ++p_; space();
        if (p_ < end_ && *p_ == '}') { ++p_; return true; }
        while (true) {
            space();
            v.fields.emplace_back();
            if (p_ >= end_ || *p_ != '"' || !string(v.fields.back().first)) return fail("expected a name in quotes");
            space();
            if (p_ >= end_ || *p_ != ':') return fail("expected :");
            ++p_; space();
            if (!value(v.fields.back().second, depth + 1)) return false;
            space();
            if (p_ < end_ && *p_ == ',') { ++p_; continue; }
            if (p_ < end_ && *p_ == '}') { ++p_; return true; }
            return fail("expected , or }");
        }
    }
    bool hex4(unsigned &u) {
        if (end_ - p_ < 4) return fail("bad \\u");
        char *stop = nullptr;
        const std::string h(p_, 4);
        u = unsigned(std::strtoul(h.c_str(), &stop, 16));
        p_ += 4;
        return *stop == 0 || fail("bad \\u");
    }
    bool string(std::string &s) {
        ++p_;
        while (p_ < end_ && *p_ != '"') {
            if (*p_ != '\\') { s += *p_++; continue; }
            if (++p_ >= end_) break;
            const char c = *p_++;
            switch (c) {
            case 'n': s += '\n'; break;
            case 't': s += '\t'; break;
            case 'r': s += '\r'; break;
            case 'b': s += '\b'; break;
            case 'f': s += '\f'; break;
            case 'u': {
                unsigned u = 0;
                if (!hex4(u)) return false;
                if (u >= 0xD800 && u < 0xDC00 && end_ - p_ >= 6 && p_[0] == '\\' && p_[1] == 'u') {
                    unsigned lo = 0;
                    p_ += 2;
                    if (!hex4(lo)) return false;
                    u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
                }
                if (u < 0x80) s += char(u);
                else if (u < 0x800) { s += char(0xC0 | u >> 6); s += char(0x80 | (u & 63)); }
                else if (u < 0x10000) { s += char(0xE0 | u >> 12); s += char(0x80 | (u >> 6 & 63)); s += char(0x80 | (u & 63)); }
                else { s += char(0xF0 | u >> 18); s += char(0x80 | (u >> 12 & 63)); s += char(0x80 | (u >> 6 & 63)); s += char(0x80 | (u & 63)); }
                break;
            }
            default: s += c;
            }
        }
        if (p_ >= end_) return fail("a text has no closing quote");
        ++p_;
        return true;
    }
    const char *begin_, *p_, *end_;
    std::string error_ = "not JSON";
};
