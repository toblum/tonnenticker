#pragma once

#include <memory>

#include "platform.h"
#include "settings.h"

namespace tonnenticker {

// The whole app. LVGL keeps global state, so only one App may exist at a time.
class App {
public:
    explicit App(Platform& platform, const Settings& settings = {});
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // Call continuously, about every 5 ms.
    void update();

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace tonnenticker
