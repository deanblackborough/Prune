#include "prune/scene/sprite_animation.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "prune/scene/sprite_sheet_layout.hpp"

namespace prune {

  void advance_animation(ObjectRuntimeState& state, int frame_count,
                         float frames_per_second, bool loop,
                         float dt) noexcept {
    if (frame_count <= 1) {
      state.frame = 0;
      state.frame_elapsed = 0.0f;
      return;
    }

    state.frame = std::clamp(state.frame, 0, frame_count - 1);

    if (!std::isfinite(frames_per_second) || frames_per_second <= 0.0f ||
        !std::isfinite(dt) || dt <= 0.0f) {
      return;
    }

    const double rate = static_cast<double>(frames_per_second);
    const double total =
        static_cast<double>(state.frame_elapsed) + static_cast<double>(dt);
    const double steps = std::floor(total * rate);
    const double remainder =
        std::clamp(total - (steps / rate), 0.0, 1.0 / rate);

    if (steps < 1.0) {
      state.frame_elapsed = static_cast<float>(remainder);
      return;
    }

    const int last = frame_count - 1;

    if (loop) {
      const int advance =
          static_cast<int>(std::fmod(steps, static_cast<double>(frame_count)));
      state.frame = (state.frame + advance) % frame_count;
      state.frame_elapsed = static_cast<float>(remainder);
      return;
    }

    if (static_cast<double>(state.frame) + steps >= static_cast<double>(last)) {
      state.frame = last;
      state.frame_elapsed = 0.0f;
      return;
    }

    state.frame += static_cast<int>(steps);
    state.frame_elapsed = static_cast<float>(remainder);
  }

  void advance_sprite_animations(GameObjectManager& objects,
                                 const SpriteSheetLibrary& library, float dt) {
    for (GameObject& object : objects.objects()) {
      const SpriteSheetVisual* active = object.active_sprite_sheet();

      if (active == nullptr || !object.lifecycle.active) {
        continue;
      }

      const SpriteSheetVisual& visual = *active;
      std::optional<int> frame_count;

      if (const SpriteSheet* sheet = library.find_sheet(visual.sheet)) {
        if (const SheetSprite* sprite = sheet->find_sprite(visual.sprite)) {
          frame_count = sprite_frame_count(*sheet, *sprite);
        }
      }

      advance_animation(object.runtime, frame_count.value_or(0),
                        visual.frames_per_second, visual.loop, dt);
    }
  }

} // namespace prune
