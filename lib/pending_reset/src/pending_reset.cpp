#include "pending_reset.h"

namespace tonnenticker {

void complete_pending_reset(ResetFlash& flash) {
    bool marked = false;  // Once seen, nothing but the finished work makes up for it.
    for (int failures = 1;; ++failures) {
        if (!marked) {
            const ResetFlash::Mark mark = flash.read_mark();
            if (mark == ResetFlash::Mark::kMissing) return;
            marked = mark == ResetFlash::Mark::kThere;
        }
        if (marked && flash.erase_data() && flash.erase_mark()) return;
        flash.wait(failures);
    }
}

}  // namespace tonnenticker
