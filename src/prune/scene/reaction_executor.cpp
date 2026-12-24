#include "prune/scene/reaction_executor.hpp"

#include "prune/core/overloaded.hpp"
#include "prune/scene/object_state.hpp"

namespace prune {

  void apply_reaction(ReactionTargets targets, const Reaction& reaction,
                      GameObjectId subject, bool preview) {
    std::visit(
        overloaded{
            [&](const FadeBackground& fade) {
              start_background_fade(targets.effects, fade, preview);
            },
            [&](const PlaySound& sound) { targets.sounds.request(sound.name); },
            [&](const FlashScreen& flash) {
              start_screen_flash(targets.effects, flash, preview);
            },
            [&](const FadeScreen& fade) {
              start_screen_fade(targets.effects, fade, preview);
            },
            [&](const ShakeScreen& shake) {
              start_screen_shake(targets.effects, shake, preview);
            },
            [&](const PlayAnimation& animation) {
              if (GameObject* object = targets.objects.get_by_id(subject)) {
                static_cast<void>(start_one_shot(*object, animation, preview));
              }
            },
        },
        reaction);
  }

} // namespace prune
