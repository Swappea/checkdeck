// Which checklist the aircraft and its liveries use: changed by the pilot, and taken back. It is
// kept in the settings. No X-Plane in here.
#pragma once
#include "Livery.h"
#include "Shelf.h"

#include <functional>
#include <map>
#include <vector>

class Uses : OnlyOne {
public:
    Uses(Hangar &hangar, const Shelf &shelf, Settings &settings) : hangar_(hangar), shelf_(shelf), settings_(settings) {}

    bool hasOwn(const Now &now, const std::set<std::string> &usable) const;      // this livery has a checklist of its own, out of these
    void useForLivery(const Now &now, const std::string &file);
    void useForAircraft(const std::string &file);
    void useForOthers(const Now &now, const std::string &file);           // every livery without one of its own. Can be taken back
    void link(const Now &now, const std::string &file, const std::string &names, bool on);      // "=" and a name in each line: "=" alone is the aircraft's own paint
    bool takeBack();                           // false: there is nothing to take back
    size_t steps() const { return before_.size(); }
    void forget() { before_.clear(); }

    // With the first link the aircraft's own checklist is settled: the other liveries keep it,
    // whatever files come and go beside it.
    void settle();
    // The file has a copy now that is changed instead. Whoever used it goes along: the other
    // liveries, and the aircraft if this was its checklist and not only this livery's.
    void moved(const std::string &from, const std::string &to, bool aircrafts);
    void forgetAircrafts();                    // which one the pilot picked for it

private:
    struct Before { Links links; std::map<std::string, std::string> used; };
    using Usable = std::set<std::string>;
    void change(const Now &now, const std::function<void(const std::vector<std::string> &acfs, const Usable &usable)> &how);

    Hangar &hangar_;
    const Shelf &shelf_;
    Settings &settings_;
    std::vector<Before> before_;
};
