// Runs all tests, then looks at the real checklists named on the command line.
#include "Edit.h"
#include "Eye.h"
#include "check.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

// Items written back as they are, every seventh: not a letter of the file may change.
void writtenBack(std::string same, const Profile &q) {
    std::string err;
    Edited w;
    if (!same.empty() && same.back() != '\n') same += '\n';
    for (size_t n = 0; n < q.items.size(); n += 7) {
        const Item &j = q.items[n];
        std::string ask = "item " + std::to_string(n) + "\n" + j.text + (j.action.empty() && j.panel.empty() ? "" : " | " + j.action) + (j.panel.empty() ? "" : " | " + j.panel);
        for (const auto &l : j.lines) ask += "\n" + l;
        CHECK(edit(same, ask, w, err) && w.text == same);
    }
}

void realChecklist(const char *path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream o; o << f.rdbuf();
    Profile q;
    std::string err;
    double x = 0, y = 0, s = 0;
    CHECK(parseProfile(o.str(), q, err) && !q.problemCount);
    for (const auto &x : q.problems) std::printf("%s, line %d: %s\n", path, x.line, x.text.c_str());
    if (q.items.empty()) { std::printf("%s: %s\n", path, err.c_str()); return; }
    int look = 0, self = 0;
    for (const auto &j : q.items) {
        look += !j.at.empty(); self += !j.when.empty();
        if (j.at.empty()) continue;
        const Pose v = lookAt(j, q.hasSeat ? q.seat : Vec3{-0.34, 0.795, -4.652});
        for (const auto &t : j.at)
            if (!project(v, t, 1920, 1080, x, y, s) || x < 60 || x > 1860 || y < 60 || y > 1020) { ++bad; std::printf("line %d: %s is off the screen: %.0f %.0f\n", j.line, j.text.c_str(), x, y); }
    }
    writtenBack(o.str(), q);
    std::printf("%s: %zu items, %d with a place to look at, %d can tick themselves\n", path, q.items.size(), look, self);
}

} // namespace

int main(int argc, char **argv) {
    testReading();
    testChanges();
    testImport();
    testTicking();
    testEye();
    testSettings();
    testView();
    testWindow();
    testActions();
    testEditor();
    testPhone();
    testSession();
    testLiveries();
    for (int i = 1; i < argc; ++i) realChecklist(argv[i]);
    std::printf("%d checks, %d failed\n", all, bad);
    return bad != 0;
}
