#pragma once

#include "prune/scene/world_scene_editor.hpp"
#include "prune/tooling/platformer/platformer.hpp"

namespace prune {

  class PlatformerEditor final : public WorldSceneEditor {
  public:
    void draw_scene_tools(Scene& scene) override;
    void draw_scene_inspector(Scene& scene, GameObject& selected) override;
    void discard_pending_edits() override;

  private:
    Platformer m_platformer_tools;
  };

} // namespace prune
