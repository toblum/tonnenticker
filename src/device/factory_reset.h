#pragma once

#include <functional>

namespace tonnenticker {

// Erasing takes long enough for a power cut in between. So a reset first leaves a mark in the
// flash, and the next start erases everything before anybody reads it. The mark goes last: a start
// that finds it does the whole work again.

// Leaves the mark. The caller has to restart the board. False if the flash does not work.
bool request_factory_reset();

// Call at the start, before anything opens the storage. Does not return while the flash fails, see
// pending_reset.h, and calls `report` once if that takes long.
void carry_out_factory_reset(const std::function<void()>& report);

}  // namespace tonnenticker
