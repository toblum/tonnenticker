#pragma once

namespace tonnenticker {

// The flash as the factory reset needs it. Anything can fail there at any time.
class ResetFlash {
public:
    enum class Mark { kMissing, kThere, kUnreadable };

    virtual ~ResetFlash() = default;
    virtual Mark read_mark() = 0;
    // Erases everything but the mark and makes the empty storage usable. Can be repeated.
    virtual bool erase_data() = 0;
    virtual bool erase_mark() = 0;
    // Waits for a second. `failures` are those in a row so far.
    virtual void wait(int failures) = 0;
};

// Completes a factory reset that the last run has started, if any. Returns as soon as it is certain
// that no half-erased data is left, and until then nobody may open the storage. So a flash that does
// not work stops the device here, without a restart and without erasing anything that is not marked.
void complete_pending_reset(ResetFlash& flash);

}  // namespace tonnenticker
