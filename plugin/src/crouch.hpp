// The character crouches when the player does, and also with the button. Decides
// which of the two asks for it, and how high the eyes are. See docs/furtividade.md.
#pragma once

namespace coc {

// Heights are above the feet of the character, in units of the game.
struct EyeHeights {
    float camera = 0; // of the game, now
    float head = 0; // of the player, from where it was when recentred
};

class Crouch {
public:
    // The first time a character is seen, as the game has it.
    void start(bool crouched);

    // Once per frame while the player moves the character. Lowered is how far
    // the head went down and depth how far is a crouch, both in metres, and a
    // depth of 0 is never. Asked is what the game was last told, by the button
    // or by the mod. Pressed is the button, since the last call. Returns what
    // the game has to be told.
    bool update(float lowered, float depth, bool asked, bool pressed);

    // Once per frame, always. The ceiling is the first thing over the head of a
    // crouched character, and kNoCeiling if there is none.
    void tick(bool crouched, float camera, float ceiling, float units_per_meter, float seconds);

    // What to add to the height of the camera. Crouching with the body it takes
    // away what the game lowers, as the head went down already.
    float lift(EyeHeights now) const;

    bool low() const { return low_; } // the body of the player
    bool latched() const { return latched_; } // with the button

    static constexpr float kNoCeiling = 1e6f;

private:
    bool low_ = false, latched_ = false;
    bool told_ = false; // what the game was
    float sunk_ = 0; // from 0 to 1, how much the button is what lowers the eyes
    float active_ = 0; // the same, of all of this
    float up_for_ = 1; // seconds since the character stood
    float standing_ = 162; // of the camera, until it is seen. Measured in the game
    float limit_ = kNoCeiling; // of the eyes
    float units_ = 100;
};

} // namespace coc
