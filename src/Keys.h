// The two secrets, and the file they lie in. No X-Plane in here.
//
// Any web page open on this PC can write datarefs: X-Plane's web server does not ask who it is.
// Most of ours only do what the pilot could undo in a moment, but a change is written to a file.
// So a change needs the key, which our own windows get and which lies in a file, where a web page
// cannot read it. The code is for a phone, and lets it tick and look: see Phone.h.
#pragma once
#include "OnlyOne.h"

#include <string>

class Keys : OnlyOne {
public:
    explicit Keys(bool (*save)(const std::string &text)) : save_(save) {}

    void read(const std::string &text);        // the file's; what is missing or wrong in it is made new
    bool newCode();                            // false: it could not be saved
    // Not saved, the file still has the code from before, which is to be good no more: after a
    // restart it would be. So nobody gets in until there is one that is saved.
    bool codeCounts() const { return saved_; }

    bool opens(const std::string &given) const { return !key_.empty() && given == key_; }
    const std::string &key() const { return key_; }
    const std::string &code() const { return code_; }

private:
    bool save() const { return save_(key_ + "\n" + code_ + "\n"); }

    bool (*save_)(const std::string &text);
    std::string key_, code_;
    bool saved_ = true;
};
