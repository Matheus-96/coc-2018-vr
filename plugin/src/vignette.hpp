// Darkens the edges of the view while the player moves without moving their own
// body. An option for comfort, off by default. See docs/perfil.md.
#pragma once

#include <array>
#include <memory>
#include <optional>

struct ID3D11Device;
struct ID3D11Texture2D;

namespace coc {

// When it is seen: it comes and goes smoothly.
class VignetteFade {
public:
    // Once per frame. Returns how dark the edges are, from 0 to 1.
    float update(bool moving, float seconds);

private:
    float strength_ = 0;
    float hold_ = 0; // seconds that it stays after the last movement
};

// How far each edge of the image of an eye is from what is straight ahead: the
// tangents of the angles, positive to the right and up.
struct EyeEdges {
    float left, right, top, bottom;
};

// From the projection of UEVR. Empty when there is none yet.
std::optional<EyeEdges> edges_of(const float (&projection)[4][4]);

class VignettePainter {
public:
    VignettePainter();
    ~VignettePainter();

    // On the thread that uses the immediate context, which is left as it was.
    // The texture has the image of both eyes, side by side. What is within the
    // clear angle, in degrees from side to side, does not change. False when
    // Direct3D refuses it.
    bool draw(ID3D11Device* device, ID3D11Texture2D* texture, const std::array<EyeEdges, 2>& eyes, float strength, float clear_angle);
    void reset();

private:
    struct Resources;
    std::unique_ptr<Resources> resources_;
};

} // namespace coc
