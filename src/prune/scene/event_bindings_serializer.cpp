#include "prune/scene/event_bindings_serializer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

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

  } // namespace

  void
  EventBindingsSerializer::save_to_node(const EventBindingLibrary& bindings,
                                        YAML::Node& root) {
    YAML::Node states(YAML::NodeType::Sequence);

    for (const StateBinding& binding : bindings.states) {
      states.push_back(make_state_node(binding));
    }

    root["events"]["states"] = states;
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

    const YAML::Node states = events["states"];

    if (!states) {
      bindings = {};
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

    EventBindingLibrary loaded;

    for (std::size_t i = 0; i < states.size(); ++i) {
      StateBinding binding;

      if (!load_state_binding(states[i], loaded,
                              "events.states[" + std::to_string(i) + "]",
                              binding, error)) {
        return false;
      }

      loaded.states.push_back(std::move(binding));
    }

    bindings = std::move(loaded);
    return true;
  }

} // namespace prune
