// Numbers to and from text, always with a point: strtod and printf use a comma instead when
// another plugin has switched the program to a language that does.
#pragma once
#include <cmath>
#include <locale>
#include <sstream>
#include <string>

inline bool toNumber(const std::string &s, double &out) {      // all of it, and a number one can count with
    std::istringstream in(s);
    in.imbue(std::locale::classic());
    double v = 0;
    if (!(in >> v) || !std::isfinite(v) || in.peek() != std::istringstream::traits_type::eof()) return false;
    out = v;
    return true;
}

inline std::string withDigits(double v, int digits) {          // so many that count: 0.1234 with 3 is 0.123
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o.precision(digits);
    o << v;
    return o.str();
}

inline std::string withPlaces(double v, int places) {          // so many after the point
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o.setf(std::ios::fixed);
    o.precision(places);
    o << v;
    return o.str();
}
