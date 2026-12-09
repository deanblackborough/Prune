#pragma once

#include "prune/scene/scene_editor.hpp"

namespace prune {

  class Scene;

  // Presentation shared by every WorldScene-based editor: the generic
  // role-label viewport overlay. It reads scene state only through Scene's
  // public interface, so it needs no access to WorldScene's protected members.
  // Scene-specific tools and inspector content stay pure virtual here, for each
  // concrete XEditor to provide.
  class WorldSceneEditor : public SceneEditor {
  public:
    void draw_viewport_overlays(Scene& scene) override;

  protected:
    WorldSceneEditor() = default;
  };

} // namespace prune
