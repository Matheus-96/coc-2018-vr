#include "inspect.hpp"

namespace coc {

Rotator HandTurn::update(Rotator object, Rotator camera, Quat hand, Quat room) {
    const std::optional<Quat> last = last_;
    last_ = hand;
    if (!last) return object;
    // How the hand turned, seen by who faces the panel.
    const Quat turned = rotation_to_unreal(room * (hand * inverse(*last)) * inverse(room));
    // The image on the panel is what the camera sees.
    const Quat view = quat_from_rotator(camera);
    return rotator_from_quat(view * turned * inverse(view) * quat_from_rotator(object));
}

} // namespace coc
