// The aircraft, its livery and the folders as X-Plane has them. What else the plugin does when
// the checklist changes, it gives as Hooks.
#pragma once
#include "Hangar.h"

class RealHangar final : public Hangar {
public:
    struct Hooks { void (*saveSettings)(), (*checklistGoes)(), (*checklistEdited)(); };
    explicit RealHangar(const Hooks &hooks) : hooks_(hooks) {}

    Aircraft aircraft() const override;
    std::string title() const override;
    std::string livery() const override;
    std::filesystem::path root() const override;
    std::filesystem::path shipped() const override;
    double now() const override;
    void log(const std::string &line) const override;
    void saveSettings() override { hooks_.saveSettings(); }
    void checklistGoes() override { hooks_.checklistGoes(); }
    void checklistEdited() override { hooks_.checklistEdited(); }

private:
    Hooks hooks_;
};
