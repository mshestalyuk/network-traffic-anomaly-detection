#pragma once

#include <chrono>

namespace tcd {

class Timer {
public:
    Timer() { reset(); }
    void reset() { start = std::chrono::steady_clock::now(); }
    double seconds() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }

private:
    std::chrono::steady_clock::time_point start;
};

}
