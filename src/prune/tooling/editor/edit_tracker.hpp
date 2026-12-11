#pragma once

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include "imgui.h"

namespace prune::tooling::editor {

  template <typename T> class EditTracker {
  public:
    void capture_if_activated(const T& before) {
      if (!ImGui::IsItemActivated()) {
        return;
      }

      const ImGuiID id = ImGui::GetItemID();
      std::erase_if(m_pending,
                    [id](const Pending& entry) { return entry.id == id; });
      m_pending.push_back({id, before});
    }

    [[nodiscard]] std::optional<T> take_before_if_deactivated_after_edit() {
      if (!ImGui::IsItemDeactivatedAfterEdit()) {
        return std::nullopt;
      }

      const auto owned =
          std::ranges::find(m_pending, ImGui::GetItemID(), &Pending::id);
      if (owned == m_pending.end()) {
        return std::nullopt;
      }

      std::optional<T> before = std::move(owned->before);
      m_pending.erase(m_pending.begin(), owned + 1);
      return before;
    }

    [[nodiscard]] std::optional<T> take_pending() {
      if (m_pending.empty()) {
        return std::nullopt;
      }

      std::optional<T> before = std::move(m_pending.back().before);
      m_pending.clear();
      return before;
    }

    void reset() noexcept { m_pending.clear(); }

  private:
    struct Pending {
      ImGuiID id;
      T before;
    };

    std::vector<Pending> m_pending;
  };

} // namespace prune::tooling::editor
