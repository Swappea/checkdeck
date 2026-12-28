// The settings, written down and read again.
#include "Settings.h"
#include "check.h"

void testSettings() {
    Settings o, o2;
    o.lookBack = 0; o.left = -1920; o.textSize = 2; o.selfTick = 1;
    o2.read(o.text() + "\nnonsense\ntext_size 9\nself_tick\n");
    CHECK(o2 == o && o2.textSize == 2 && o2.selfTick == 1 && !(o == Settings()));
    CHECK(Settings().autoNext == 0 && Settings().ownFrame == 1);
    CHECK(std::string(kSettings[6].name) == "auto_next" && kSettings[0].value == &Settings::selfTick);      // the commands go by number
    CHECK(Settings().selfTick == 0);                     // ticking by itself is asked for, not given
    Settings mine, again;
    mine.used["my jet.acf"] = "Aircraft/My Jet/my jet_checkdeck_2.txt";
    again.read(mine.text() + "use\t\tx\nuse\ty\n");
    CHECK(again.used == mine.used && again.used.size() == 1);
}
