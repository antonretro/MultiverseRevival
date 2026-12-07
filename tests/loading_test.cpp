// The loading indicator's timing (engine/ui/Loading.h): a wait shows only after 150 ms, and once shown stays up at least 300 ms.
// Run: build/mvr_loading_tests   (exit code 0 = all passed). No window; times are passed in, so nothing sleeps.
#include <cstdio>
#include "engine/ui/Loading.h"

using mvr::LoadingIndicator;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

int main() {
    {  // a fast load never shows
        LoadingIndicator li;
        const int id = li.begin("Loading music", false, 10.0);
        CHECK(!li.visible(10.0), "hidden at once");
        CHECK(!li.visible(10.10), "hidden at 100 ms");
        li.end(id, 10.12);
        CHECK(!li.visible(10.12), "a 120 ms load never shows");
        CHECK(!li.visible(10.5), "still hidden afterwards");
    }
    {  // a slow load shows after 150 ms, stays 300 ms
        LoadingIndicator li;
        const int id = li.begin("Loading theme", false, 20.0);
        CHECK(!li.visible(20.149), "hidden at 149 ms");
        CHECK(li.visible(20.150), "shown at 150 ms");
        CHECK(li.label() == "Loading theme", "label");
        li.end(id, 20.20);
        CHECK(li.visible(20.20), "ended 50 ms after showing: still up");
        CHECK(li.visible(20.449), "still up at 299 ms after showing");
        CHECK(!li.visible(20.450), "gone 300 ms after showing");
    }
    {  // a long load: stays while open, goes the moment the minimum has passed
        LoadingIndicator li;
        const int id = li.begin("Loading level", false, 30.0);
        CHECK(li.visible(31.0), "shown at 1 s");
        li.end(id, 35.0);
        CHECK(!li.visible(35.0), "a long load ends right away (minimum already passed)");
    }
    {  // two overlapping waits: shown until both end; the label is the newest
        LoadingIndicator li;
        const int a = li.begin("A", false, 40.0);
        const int b = li.begin("B", false, 40.05);
        CHECK(li.visible(40.15), "overlapping waits count from the first start");
        CHECK(li.label() == "B", "newest label");
        li.end(b, 40.5);
        CHECK(li.visible(40.5) && li.label() == "A", "one left open: still shown, older label");
        li.end(a, 41.0);
        CHECK(!li.visible(41.0), "both ended: gone");
    }
    {  // an immediate (blocking) wait shows at once
        LoadingIndicator li;
        const int id = li.begin("Opening level", true, 50.0);
        CHECK(li.visible(50.0), "blocking wait shown at once");
        li.end(id, 50.01);
        CHECK(li.visible(50.2), "blocking wait still held to the minimum");
        CHECK(!li.visible(50.31), "then gone");
    }
    {  // a short second wait right after a shown one does not restart the delay logic wrongly
        LoadingIndicator li;
        int id = li.begin("X", false, 60.0);
        li.visible(60.2);
        li.end(id, 60.25);
        CHECK(!li.visible(60.6), "first gone");
        id = li.begin("Y", false, 61.0);
        CHECK(!li.visible(61.1), "a new wait waits its own 150 ms");
        li.end(id, 61.1);
        CHECK(!li.visible(61.5), "and a short one never shows");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
