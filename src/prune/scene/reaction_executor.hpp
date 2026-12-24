#pragma once

#include "prune/scene/game_object.hpp"
#include "prune/scene/game_object_manager.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/sound_requests.hpp"

namespace prune {

  struct ReactionTargets {
    SceneEffects& effects;
    SoundRequestQueue& sounds;
    GameObjectManager& objects;
  };

  void apply_reaction(ReactionTargets targets, const Reaction& reaction,
                      GameObjectId subject, bool preview);

} // namespace prune
