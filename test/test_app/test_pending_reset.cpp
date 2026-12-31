#include <unity.h>

#include <functional>

#include "pending_reset.h"

using namespace tonnenticker;

namespace {

using Mark = ResetFlash::Mark;

// Fails as often as told, then works.
struct FakeFlash : ResetFlash {
    bool marked = false;
    bool data = true;
    int unreadable = 0, data_failures = 0, mark_failures = 0;
    int waits = 0;
    std::function<void()> while_waiting = [] {};

    Mark read_mark() override {
        if (unreadable > 0) {
            --unreadable;
            return Mark::kUnreadable;
        }
        return marked ? Mark::kThere : Mark::kMissing;
    }
    bool erase_data() override {
        TEST_ASSERT_TRUE_MESSAGE(marked, "Erased without a mark");
        if (data_failures > 0) return --data_failures, false;
        data = false;
        return true;
    }
    bool erase_mark() override {
        TEST_ASSERT_FALSE_MESSAGE(data, "The mark goes before the data");
        if (mark_failures > 0) return --mark_failures, false;
        marked = false;
        return true;
    }
    void wait(int failures) override {
        TEST_ASSERT_EQUAL(++waits, failures);
        while_waiting();
    }
};

}  // namespace

static void test_without_a_mark_nothing_is_erased() {
    FakeFlash flash;
    complete_pending_reset(flash);
    TEST_ASSERT_TRUE(flash.data);
    TEST_ASSERT_EQUAL(0, flash.waits);
}

static void test_a_mark_erases_the_data_and_then_itself() {
    FakeFlash flash;
    flash.marked = true;
    complete_pending_reset(flash);
    TEST_ASSERT_FALSE(flash.data);
    TEST_ASSERT_FALSE(flash.marked);
}

static void test_an_unreadable_mark_is_neither_there_nor_missing() {
    for (const bool marked : {false, true}) {
        FakeFlash flash;
        flash.marked = marked;
        flash.unreadable = 50;
        flash.while_waiting = [&] { TEST_ASSERT_TRUE(flash.data); };
        complete_pending_reset(flash);
        TEST_ASSERT_EQUAL(50, flash.waits);
        TEST_ASSERT_EQUAL(marked, !flash.data);
    }
}

static void test_goes_on_until_everything_is_erased() {
    FakeFlash flash;
    flash.marked = true;
    flash.data_failures = 3;
    flash.mark_failures = 2;
    complete_pending_reset(flash);
    TEST_ASSERT_EQUAL(5, flash.waits);
    TEST_ASSERT_FALSE(flash.data);
    TEST_ASSERT_FALSE(flash.marked);
}

static void test_a_mark_once_seen_is_not_forgotten() {
    FakeFlash flash;
    flash.marked = true;
    flash.data_failures = 1;
    // From now on it could not be read any more.
    flash.while_waiting = [&] { flash.unreadable = 1000; };
    complete_pending_reset(flash);
    TEST_ASSERT_EQUAL(1, flash.waits);
    TEST_ASSERT_FALSE(flash.data);
}

void run_pending_reset_tests() {
    RUN_TEST(test_without_a_mark_nothing_is_erased);
    RUN_TEST(test_a_mark_erases_the_data_and_then_itself);
    RUN_TEST(test_an_unreadable_mark_is_neither_there_nor_missing);
    RUN_TEST(test_goes_on_until_everything_is_erased);
    RUN_TEST(test_a_mark_once_seen_is_not_forgotten);
}
