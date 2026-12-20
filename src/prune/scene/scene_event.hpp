#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "prune/scene/game_object.hpp"

namespace prune {

  namespace scene_events {
    inline constexpr std::string_view player_fired = "player_fired";
    inline constexpr std::string_view player_hit = "player_hit";
    inline constexpr std::string_view enemy_destroyed = "enemy_destroyed";
    inline constexpr std::string_view started = "scene.started";
  } // namespace scene_events

  enum class SceneEventKind { Event, StateStart, StateStop };

  struct SceneEvent {
    std::string id;
    GameObjectId subject = k_invalid_game_object_id;
    SceneEventKind kind = SceneEventKind::Event;
  };

  class SceneEventQueue {
  public:
    void emit(std::string_view event_id,
              GameObjectId subject = k_invalid_game_object_id,
              SceneEventKind kind = SceneEventKind::Event) {
      if (event_id.empty()) {
        return;
      }

      m_events.push_back(SceneEvent{std::string(event_id), subject, kind});
    }

    [[nodiscard]] std::span<const SceneEvent> pending() const noexcept {
      return std::span<const SceneEvent>{m_events.data(), m_events.size()};
    }

    void clear() noexcept { m_events.clear(); }

  private:
    std::vector<SceneEvent> m_events;
  };

} // namespace prune
