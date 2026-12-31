#pragma once

// How to tell somebody about the state of the setup, the same at the display and on a web page.

#include <string>

#include "setup.h"
#include "texts.h"

namespace tonnenticker {

struct Explanation {
    std::string title;
    std::string hint;
};

const char* describe(InputProblem problem, const Texts& text);
Explanation describe(WifiResult failure, const Texts& text);
Explanation describe(const Setup::AddressFailure& failure, const Texts& text);

// From 1 to 4
int signal_bars(int signal);

}  // namespace tonnenticker
