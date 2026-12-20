#include "prune/scene/reaction_executor.hpp"

#include "prune/core/overloaded.hpp"

namespace prune {

  void apply_reaction(ReactionTargets targets, const Reaction& reaction,
                      bool preview) {
    std::visit(
        overloaded{
            [&](const FadeBackground& fade) {
              start_background_fade(targets.effects, fade, preview);
            },
            [&](const PlaySound& sound) { targets.sounds.request(sound.name); },
            [&](const FlashScreen& flash) {
              start_screen_flash(targets.effects, flash, preview);
            },
        },
        reaction);
  }

} // namespace prune
