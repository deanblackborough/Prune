#pragma once

#include "prune/scene/reactions.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/sound_requests.hpp"

namespace prune {

  struct ReactionTargets {
    SceneEffects& effects;
    SoundRequestQueue& sounds;
  };

  void apply_reaction(ReactionTargets targets, const Reaction& reaction,
                      bool preview);

} // namespace prune
