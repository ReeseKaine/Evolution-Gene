#include "game/visualizer.h"
#include "core/intmath.h"

namespace game {

int32_t Visualizer::pick(Random& r) const {
    int32_t d = core::add(range_hi, -range_lo);
    if (d == 0) return range_lo;
    return core::add(range_lo, core::rem(r.rand(), d));
}

}  // namespace game
