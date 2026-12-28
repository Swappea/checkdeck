// The checklist on a phone, a tablet or in a browser: a small web server, only there while the
// pilot has turned it on. No X-Plane in here: the plugin tells it what to show, and asks it
// what was pressed.
//
// GET /            the page, and its few files; they are the same for everybody
// GET /live        what the checklist says now and every change of it, one line of JSON each
// POST /do         something pressed: "toggle 12", "next_and_look"
// The last two only with the code that CheckDeck's window shows, in the header X-CheckDeck-Code.
// What is pressed says in X-CheckDeck-Revision which checklist it was pressed in: there may be another by now.
#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct Asked {                          // one request
    std::string method, path, body;
    std::map<std::string, std::string> headers;      // their names in small letters
};
enum class Reading { More, Bad, Done };
// "used" is how much of "in" it took.
Reading readAsked(const std::string &in, Asked &out, size_t &used);

// What may be pressed out there. Everything else CheckDeck can do is for its own windows.
struct Pressed { std::string name; int value = 0; bool number = false; int of = -1; };      // of: the revision of the checklist that was on show
bool readPressed(const std::string &body, Pressed &out);

bool isHome(uint32_t address);          // an address no one has on the internet
std::string newCode();                  // "K7PM-3XWD", without letters that look like another
bool sameCode(const std::string &given, const std::string &code);      // small letters and no dash are fine

struct Shown { std::string type, text; };               // a file of the page
using Page = std::map<std::string, Shown>;              // by its path: "/app.js"

class Phone {
  public:
    Phone();
    ~Phone();
    bool start(bool network, const std::string &code, Page page);     // false: no port to be had
    void stop();
    bool on() const { return bool(work); }
    const std::string &address() const { return where; }                     // with its port, for the browser
    // The last of each kind goes to everybody there, and to whoever comes later.
    void tell(const std::string &kind, const std::string &json);
    std::vector<Pressed> pressed();                                   // since the last time

  private:
    struct Work;                        // what the thread has to itself
    void run(Work &w);
    std::unique_ptr<Work> work;
    std::thread thread;
    std::atomic<bool> leave{false};
    std::string where;
    std::mutex both;                    // guards the next three
    std::map<std::string, std::string> told;
    std::map<std::string, int> turn;    // goes up with each change of it
    std::vector<Pressed> heard;
};
