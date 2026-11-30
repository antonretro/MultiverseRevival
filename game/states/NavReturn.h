#pragma once
// Remembers which screen opened another one, so Back / Esc returns there (ours). A screen that has sub-screens (the profile
// opens the icon picker, the name box, the painter, and they all come back to it) calls enter() once when it is opened from
// outside, leave() when the player leaves it for good, and nothing in between.
//   profileNav.enter(Screen::Title);    // the title's profile chip
//   profileNav.enter(Screen::Options);  // Options > Profile
//   ... sub-screens come and go ...
//   screen = profileNav.leave();        // back to where it was opened from
template <class Screen>
class NavReturn {
public:
    explicit NavReturn(Screen fallback) : from_(fallback), fallback_(fallback) {}
    void enter(Screen from) { from_ = from; }
    Screen leave() {
        const Screen s = from_;
        from_ = fallback_;
        return s;
    }
    Screen peek() const { return from_; }

private:
    Screen from_, fallback_;
};
