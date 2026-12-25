// A part of a value that the game owns. The game may write it again at any time.
#pragma once

namespace coc {

class Share {
public:
    // What to write over the value that is there now. A value that is not the
    // one of the last call was written by the game, and is the new whole.
    float of(float seen, float part) {
        if (!started_ || seen != written_) whole_ = seen;
        started_ = true;
        return written_ = whole_ * part;
    }

private:
    bool started_ = false;
    float whole_ = 0, written_ = 0;
};

} // namespace coc
