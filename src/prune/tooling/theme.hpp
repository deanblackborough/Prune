#pragma once

#include <cstdint>

namespace prune::tooling {

  enum class EditorTheme { PrunePurple = 0 };

  void apply_editor_theme(EditorTheme theme = EditorTheme::PrunePurple);

  [[nodiscard]] std::uint32_t viewport_active_border_colour();

} // namespace prune::tooling
