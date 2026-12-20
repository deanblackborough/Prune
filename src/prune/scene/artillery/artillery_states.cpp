#include "prune/scene/artillery/artillery_states.hpp"

namespace prune::artillery_states {

  std::string_view tank_state(ArtilleryTurn tank, ArtilleryTurn current_turn,
                              bool projectile_active) noexcept {
    if (tank != current_turn) {
      return waiting;
    }

    return projectile_active ? shot_in_flight : aiming;
  }

} // namespace prune::artillery_states
