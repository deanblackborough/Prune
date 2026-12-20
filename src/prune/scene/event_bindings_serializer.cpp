#include "prune/scene/event_bindings_serializer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "prune/core/overloaded.hpp"
#include "prune/scene/sprite_sheet.hpp"

namespace prune {

  namespace {

    [[nodiscard]] YAML::Node make_state_node(const StateBinding& binding) {
      YAML::Node node;
      node["id"] = binding.id;
      node["sheet"] = binding.sprite.sheet;
      node["sprite"] = binding.sprite.sprite;
      node["frames_per_second"] = binding.sprite.frames_per_second;
      node["loop"] = binding.sprite.loop;
      return node;
    }

    [[nodiscard]] bool read_name(const YAML::Node& node, const char* key,
                                 const std::string& context, std::string& out,
                                 std::string& error) {
      if (!node[key]) {
        out.clear();
        return true;
      }

      out = node[key].as<std::string>();

      if (!is_valid_sheet_name_or_empty(out)) {
        error = context + "." + key + " must be a short single-line name.";
        return false;
      }

      return true;
    }

    [[nodiscard]] bool load_state_binding(const YAML::Node& node,
                                          const EventBindingLibrary& loaded,
                                          const std::string& context,
                                          StateBinding& out,
                                          std::string& error) {
      if (!node.IsMap()) {
        error = context + " is not a map.";
        return false;
      }

      if (!node["id"]) {
        error = context + ".id is missing.";
        return false;
      }

      out = {};
      out.id = node["id"].as<std::string>();

      if (!is_valid_binding_id(out.id)) {
        error = context + ".id must be a short single-line id.";
        return false;
      }

      if (loaded.find_state(out.id) != nullptr) {
        error = context + ".id is listed more than once: " + out.id;
        return false;
      }

      if (!read_name(node, "sheet", context, out.sprite.sheet, error) ||
          !read_name(node, "sprite", context, out.sprite.sprite, error)) {
        return false;
      }

      if (node["frames_per_second"]) {
        const float frames_per_second = node["frames_per_second"].as<float>();

        if (!std::isfinite(frames_per_second)) {
          error = context + ".frames_per_second must be a finite number.";
          return false;
        }

        out.sprite.frames_per_second =
            std::clamp(frames_per_second, k_min_frames_per_second,
                       k_max_frames_per_second);
      }

      if (node["loop"]) {
        out.sprite.loop = node["loop"].as<bool>();
      }

      return true;
    }

    [[nodiscard]] YAML::Node make_reaction_node(const Reaction& reaction) {
      YAML::Node node;
      node["type"] = std::string(reaction_kind_id(reaction));

      std::visit(
          overloaded{
              [&](const FadeBackground& fade) {
                node["from"] = fade.from_alpha;
                node["to"] = fade.to_alpha;
                node["seconds"] = fade.seconds;
              },
          },
          reaction);

      return node;
    }

    [[nodiscard]] YAML::Node make_event_node(const EventBinding& binding) {
      YAML::Node node;
      node["id"] = binding.id;

      YAML::Node reactions(YAML::NodeType::Sequence);

      for (const Reaction& reaction : binding.reactions) {
        reactions.push_back(make_reaction_node(reaction));
      }

      node["reactions"] = reactions;
      return node;
    }

    [[nodiscard]] bool read_finite(const YAML::Node& node, const char* key,
                                   const std::string& context, float& out,
                                   std::string& error) {
      if (!node[key]) {
        return true;
      }

      const float value = node[key].as<float>();

      if (!std::isfinite(value)) {
        error = context + "." + key + " must be a finite number.";
        return false;
      }

      out = value;
      return true;
    }

    [[nodiscard]] bool load_reaction(const YAML::Node& node,
                                     const std::string& context, Reaction& out,
                                     std::string& error) {
      if (!node.IsMap()) {
        error = context + " is not a map.";
        return false;
      }

      if (!node["type"]) {
        error = context + ".type is missing.";
        return false;
      }

      const std::string type = node["type"].as<std::string>();

      if (type != fade_background_kind) {
        error = context + ".type is not a known reaction: " + type;
        return false;
      }

      FadeBackground fade;

      if (!read_finite(node, "from", context, fade.from_alpha, error) ||
          !read_finite(node, "to", context, fade.to_alpha, error) ||
          !read_finite(node, "seconds", context, fade.seconds, error)) {
        return false;
      }

      out = clamp_fade(fade);
      return true;
    }

    [[nodiscard]] bool load_event_binding(const YAML::Node& node,
                                          const EventBindingLibrary& loaded,
                                          const std::string& context,
                                          EventBinding& out,
                                          std::string& error) {
      if (!node.IsMap()) {
        error = context + " is not a map.";
        return false;
      }

      if (!node["id"]) {
        error = context + ".id is missing.";
        return false;
      }

      out = {};
      out.id = node["id"].as<std::string>();

      if (!is_valid_binding_id(out.id)) {
        error = context + ".id must be a short single-line id.";
        return false;
      }

      if (loaded.find_event(out.id) != nullptr) {
        error = context + ".id is listed more than once: " + out.id;
        return false;
      }

      const YAML::Node reactions = node["reactions"];

      if (!reactions) {
        return true;
      }

      if (!reactions.IsSequence()) {
        error = context + ".reactions is not a list.";
        return false;
      }

      if (reactions.size() > k_max_reactions_per_event) {
        error = context + ".reactions has more than " +
                std::to_string(k_max_reactions_per_event) + " entries.";
        return false;
      }

      for (std::size_t i = 0; i < reactions.size(); ++i) {
        Reaction reaction;

        if (!load_reaction(reactions[i],
                           context + ".reactions[" + std::to_string(i) + "]",
                           reaction, error)) {
          return false;
        }

        out.reactions.push_back(std::move(reaction));
      }

      return true;
    }

    [[nodiscard]] bool load_states(const YAML::Node& states,
                                   EventBindingLibrary& loaded,
                                   std::string& error) {
      if (!states) {
        return true;
      }

      if (!states.IsSequence()) {
        error = "events.states is not a list.";
        return false;
      }

      if (states.size() > k_max_state_bindings) {
        error = "events.states has more than " +
                std::to_string(k_max_state_bindings) + " entries.";
        return false;
      }

      for (std::size_t i = 0; i < states.size(); ++i) {
        StateBinding binding;

        if (!load_state_binding(states[i], loaded,
                                "events.states[" + std::to_string(i) + "]",
                                binding, error)) {
          return false;
        }

        loaded.states.push_back(std::move(binding));
      }

      return true;
    }

    [[nodiscard]] bool load_events(const YAML::Node& events,
                                   EventBindingLibrary& loaded,
                                   std::string& error) {
      if (!events) {
        return true;
      }

      if (!events.IsSequence()) {
        error = "events.events is not a list.";
        return false;
      }

      if (events.size() > k_max_event_bindings) {
        error = "events.events has more than " +
                std::to_string(k_max_event_bindings) + " entries.";
        return false;
      }

      for (std::size_t i = 0; i < events.size(); ++i) {
        EventBinding binding;

        if (!load_event_binding(events[i], loaded,
                                "events.events[" + std::to_string(i) + "]",
                                binding, error)) {
          return false;
        }

        loaded.events.push_back(std::move(binding));
      }

      return true;
    }

  } // namespace

  void
  EventBindingsSerializer::save_to_node(const EventBindingLibrary& bindings,
                                        YAML::Node& root) {
    YAML::Node states(YAML::NodeType::Sequence);

    for (const StateBinding& binding : bindings.states) {
      states.push_back(make_state_node(binding));
    }

    root["events"]["states"] = states;

    YAML::Node events(YAML::NodeType::Sequence);

    for (const EventBinding& binding : bindings.events) {
      events.push_back(make_event_node(binding));
    }

    root["events"]["events"] = events;
  }

  bool EventBindingsSerializer::load_from_node(const YAML::Node& root,
                                               EventBindingLibrary& bindings,
                                               std::string& error) {
    const YAML::Node events = root["events"];

    if (!events) {
      bindings = {};
      return true;
    }

    if (!events.IsMap()) {
      error = "events is not a map.";
      return false;
    }

    EventBindingLibrary loaded;

    if (!load_states(events["states"], loaded, error) ||
        !load_events(events["events"], loaded, error)) {
      return false;
    }

    bindings = std::move(loaded);
    return true;
  }

} // namespace prune
