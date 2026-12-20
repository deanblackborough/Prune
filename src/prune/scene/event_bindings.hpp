#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "prune/core/defaults.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  struct StateSprite {
    std::string sheet;
    std::string sprite;
    float frames_per_second = k_default_frames_per_second;
    bool loop = true;

    [[nodiscard]] bool empty() const noexcept {
      return sheet.empty() || sprite.empty();
    }

    [[nodiscard]] bool operator==(const StateSprite&) const = default;
  };

  struct StateBinding {
    std::string id;
    StateSprite sprite;

    [[nodiscard]] bool operator==(const StateBinding&) const = default;
  };

  struct EventBinding {
    std::string id;
    std::vector<Reaction> reactions;

    [[nodiscard]] bool operator==(const EventBinding&) const = default;
  };

  struct EventBindingLibrary {
    std::vector<StateBinding> states;
    std::vector<EventBinding> events;

    [[nodiscard]] const StateBinding*
    find_state(std::string_view id) const noexcept {
      const auto found =
          std::ranges::find_if(states, [&](const StateBinding& binding) {
            return binding.id == id;
          });

      return found == states.end() ? nullptr : &*found;
    }

    [[nodiscard]] StateBinding* find_state(std::string_view id) noexcept {
      const auto found =
          std::ranges::find_if(states, [&](const StateBinding& binding) {
            return binding.id == id;
          });

      return found == states.end() ? nullptr : &*found;
    }

    [[nodiscard]] StateBinding* find_or_add_state(std::string_view id) {
      if (StateBinding* existing = find_state(id)) {
        return existing;
      }

      if (states.size() >= k_max_state_bindings) {
        return nullptr;
      }

      states.push_back(StateBinding{std::string(id), {}});
      return &states.back();
    }

    [[nodiscard]] const EventBinding*
    find_event(std::string_view id) const noexcept {
      const auto found =
          std::ranges::find_if(events, [&](const EventBinding& binding) {
            return binding.id == id;
          });

      return found == events.end() ? nullptr : &*found;
    }

    [[nodiscard]] EventBinding* find_event(std::string_view id) noexcept {
      const auto found =
          std::ranges::find_if(events, [&](const EventBinding& binding) {
            return binding.id == id;
          });

      return found == events.end() ? nullptr : &*found;
    }

    [[nodiscard]] EventBinding* find_or_add_event(std::string_view id) {
      if (EventBinding* existing = find_event(id)) {
        return existing;
      }

      if (events.size() >= k_max_event_bindings) {
        return nullptr;
      }

      events.push_back(EventBinding{std::string(id), {}});
      return &events.back();
    }

    [[nodiscard]] bool empty() const noexcept {
      return states.empty() && events.empty();
    }

    [[nodiscard]] bool operator==(const EventBindingLibrary&) const = default;
  };

  [[nodiscard]] inline bool is_valid_binding_id(std::string_view id) noexcept {
    return !id.empty() && id.size() <= k_max_event_id_length &&
           std::ranges::none_of(id, [](char character) {
             const auto code = static_cast<unsigned char>(character);
             return code < 0x20 || code == 0x7f;
           });
  }

  [[nodiscard]] std::optional<SpriteSheetVisual>
  state_sprite_visual(const StateSprite& sprite);

  enum class StateSpriteStatus {
    Unset,
    NeedsSprite,
    NotInSheets,
    NoDrawableCell,
    Ready
  };

  [[nodiscard]] StateSpriteStatus
  state_sprite_status(const SpriteSheetLibrary* library,
                      const StateSprite& sprite);

} // namespace prune
