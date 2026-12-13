#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <tuple>
#include <utility>

#include <SDL2/SDL.h>
#include <SDL_ttf.h>

namespace prune {

  inline constexpr int k_max_text_texture_width = 4096;

  struct TextTexture {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
  };

  class TextCache {
  public:
    TextCache() = default;
    ~TextCache();

    TextCache(const TextCache&) = delete;
    TextCache& operator=(const TextCache&) = delete;

    [[nodiscard]] TextTexture texture(SDL_Renderer* renderer,
                                      const std::string& font_key,
                                      int raster_size, const std::string& text);

    void sweep() noexcept;
    void clear() noexcept;

    [[nodiscard]] std::size_t texture_count() const noexcept {
      return m_textures.size();
    }

    [[nodiscard]] std::size_t font_count() const noexcept {
      return m_fonts.size();
    }

  private:
    struct FontEntry {
      TTF_Font* font = nullptr;
      bool opened = false;
      bool used = false;
    };

    struct TextEntry {
      TextTexture texture;
      bool used = false;
    };

    using FontKey = std::pair<std::string, int>;
    using TextKey = std::tuple<std::string, int, std::string>;

    [[nodiscard]] static TTF_Font*
    open_font(FontEntry& entry, const std::string& font_key, int raster_size);
    [[nodiscard]] static TextTexture render_text(SDL_Renderer* renderer,
                                                 TTF_Font* font,
                                                 const std::string& text);

    std::map<FontKey, FontEntry> m_fonts;
    std::map<TextKey, TextEntry> m_textures;
  };

} // namespace prune
