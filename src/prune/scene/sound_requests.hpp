#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prune {

  class SoundRequestQueue {
  public:
    void request(std::string_view sound_name) {
      if (sound_name.empty()) {
        return;
      }

      m_names.emplace_back(sound_name);
    }

    [[nodiscard]] std::span<const std::string> pending() const noexcept {
      return std::span<const std::string>{m_names.data(), m_names.size()};
    }

    void clear() noexcept { m_names.clear(); }

    [[nodiscard]] bool operator==(const SoundRequestQueue&) const = default;

  private:
    std::vector<std::string> m_names;
  };

} // namespace prune
