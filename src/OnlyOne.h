// For what there is one of, such as the owner of a window: X-Plane keeps its address, and a copy
// would close the same window a second time.
#pragma once

class OnlyOne {
public:
    OnlyOne(const OnlyOne &) = delete;
    OnlyOne &operator=(const OnlyOne &) = delete;

protected:
    OnlyOne() = default;
    ~OnlyOne() = default;
};
