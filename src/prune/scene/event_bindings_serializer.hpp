#pragma once

#include <string>

#include <yaml-cpp/yaml.h>

#include "prune/scene/event_bindings.hpp"

namespace prune {

  class EventBindingsSerializer {
  public:
    static void save_to_node(const EventBindingLibrary& bindings,
                             YAML::Node& root);

    [[nodiscard]] static bool load_from_node(const YAML::Node& root,
                                             EventBindingLibrary& bindings,
                                             std::string& error);
  };

} // namespace prune
