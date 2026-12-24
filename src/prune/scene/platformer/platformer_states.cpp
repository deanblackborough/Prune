#include "prune/scene/platformer/platformer_states.hpp"

#include <cmath>

namespace prune::platformer_states {

  namespace {
    constexpr float k_min_run_speed = 1.0f;
  } // namespace

  std::string_view player_state(bool grounded,
                                const Velocity& velocity) noexcept {
    if (!grounded) {
      return velocity.y < 0.0f ? jumping : falling;
    }

    return std::abs(velocity.x) > k_min_run_speed ? running : idle;
  }

} // namespace prune::platformer_states
