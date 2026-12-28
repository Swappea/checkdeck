#include "Lines.h"

#include <algorithm>
#include <cctype>

std::string trimmed(const std::string &s) {
    const auto a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool startsWith(const std::string &line, const std::string &small) {
    return line.size() >= small.size() && std::equal(small.begin(), small.end(), line.begin(), [](char s, char l) { return std::tolower((unsigned char)l) == s; });
}
bool isKey(const std::string &line, const std::string &key) {
    return startsWith(line, key) && trimmed(line.substr(key.size())).substr(0, 1) == ":";
}
std::string valueOf(const std::string &line) { return trimmed(line.substr(line.find(':') + 1)); }
bool indented(const std::string &s) { return !s.empty() && (s[0] == ' ' || s[0] == '\t'); }

namespace {

void append(std::vector<Line> &to, const std::vector<Line> &from) { to.insert(to.end(), from.begin(), from.end()); }

class LineReader {
public:
    Doc read(const std::vector<std::string> &lines);

private:
    void take(const std::string &raw, const std::string &text, int number);
    void section(const std::string &raw);
    void part(const std::string &raw, bool isItem, int number);
    bool aboutSection(const std::string &raw, const std::string &text) const;
    std::vector<Line> takeLead();
    std::vector<Line> &before();
    void settle(std::vector<Line> &to) { append(to, loose_); loose_.clear(); }

    Doc d_;
    std::vector<Line> loose_;          // comments and blank lines: whose they are shows later
    int items_ = 0;
};

// Comments right above something belong to it; a blank line ends that.
std::vector<Line> LineReader::takeLead() {
    auto i = loose_.end();
    while (i != loose_.begin() && !trimmed((i - 1)->text).empty()) --i;
    std::vector<Line> lead(i, loose_.end());
    loose_.erase(i, loose_.end());
    return lead;
}

// What comes before the present line, that is not its own, goes to what was before it.
std::vector<Line> &LineReader::before() {
    if (d_.lists.empty()) return d_.top;
    List &l = d_.lists.back();
    return l.parts.empty() ? l.head : l.parts.back().lines;
}

// About the section as long as it has no item, also below a heading: as parseProfile sees it.
bool LineReader::aboutSection(const std::string &raw, const std::string &text) const {
    if (d_.lists.empty() || indented(raw) || !(isKey(text, "group") || isKey(text, "only for"))) return false;
    const auto &parts = d_.lists.back().parts;
    return std::none_of(parts.begin(), parts.end(), [](const Part &p) { return p.isItem; });
}

void LineReader::section(const std::string &raw) {
    List l;
    l.head = takeLead();
    l.head.push_back({raw});
    settle(d_.lists.empty() ? d_.top : d_.lists.back().tail);
    d_.lists.push_back(l);
}

void LineReader::part(const std::string &raw, bool isItem, int number) {
    Part p;
    p.lines = takeLead();
    p.isItem = isItem;
    p.lines.push_back({raw, isItem ? items_++ : -1});
    settle(before());
    if (isItem) d_.at.push_back(number);
    d_.lists.back().parts.push_back(p);
}

void LineReader::take(const std::string &raw, const std::string &text, int number) {
    if (text.empty() || text[0] == '#') {
        loose_.push_back({raw});
    } else if (text[0] == '[') {
        section(raw);
    } else if (aboutSection(raw, text)) {
        settle(before());
        d_.lists.back().head.push_back({raw});
    } else if (d_.lists.empty() || indented(raw)) {
        settle(before());
        before().push_back({raw});
    } else {
        part(raw, text.compare(0, 2, "--") != 0, number);
    }
}

Doc LineReader::read(const std::vector<std::string> &lines) {
    int number = 0;
    for (const auto &raw : lines) take(raw, trimmed(raw), ++number);
    settle(d_.lists.empty() ? d_.top : d_.lists.back().tail);
    return std::move(d_);
}

} // namespace

Doc readLines(const std::vector<std::string> &lines) { return LineReader().read(lines); }

std::vector<Line> writeLines(const Doc &d) {
    std::vector<Line> out = d.top;
    for (const auto &l : d.lists) {
        append(out, l.head);
        for (const auto &p : l.parts) append(out, p.lines);
        append(out, l.tail);
    }
    return out;
}

bool findItem(const Doc &d, int item, size_t &list, size_t &part) {
    if (item < 0) return false;
    for (list = 0; list < d.lists.size(); ++list)
        for (part = 0; part < d.lists[list].parts.size(); ++part)
            for (const auto &l : d.lists[list].parts[part].lines)
                if (l.item == item) return true;
    return false;
}
