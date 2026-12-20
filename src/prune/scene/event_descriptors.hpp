#pragma once

#include <string_view>

namespace prune {

  struct StateDescriptor {
    std::string_view id;
    std::string_view label;
    std::string_view owner;
  };

  struct EventDescriptor {
    std::string_view id;
    std::string_view label;
    std::string_view owner;
    bool has_subject = false;
  };

} // namespace prune
