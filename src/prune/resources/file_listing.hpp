#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace prune {

  struct FileListing {
    std::vector<std::string> names;
    std::error_code error;
  };

  using FileNamePredicate = bool (*)(std::string_view) noexcept;

  [[nodiscard]] bool is_plain_file_name(std::string_view name,
                                        std::string_view extension,
                                        std::size_t max_length) noexcept;

  [[nodiscard]] FileListing list_files(const std::filesystem::path& folder,
                                       FileNamePredicate is_valid);

} // namespace prune
