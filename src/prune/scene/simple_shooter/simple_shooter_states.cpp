#include "prune/scene/simple_shooter/simple_shooter_states.hpp"

namespace prune::simple_shooter_states {

  std::string_view player_state(const Velocity& velocity) noexcept {
    return velocity.x != 0.0f || velocity.y != 0.0f ? walking : standing;
  }

} // namespace prune::simple_shooter_states
