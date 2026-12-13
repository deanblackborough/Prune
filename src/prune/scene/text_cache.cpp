#include "prune/scene/text_cache.hpp"

#include <memory>

#include "prune/resources/fonts.hpp"

namespace prune {

  namespace {

    using SurfacePtr = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>;

    [[nodiscard]] std::string
    fit_to_width(TTF_Font* font, const std::string& text, int max_width) {
      int extent = 0;
      int count = 0;

      if (TTF_MeasureUTF8(font, text.c_str(), max_width, &extent, &count) !=
          0) {
        return {};
      }

      std::size_t bytes = 0;

      for (int i = 0; i < count && bytes < text.size(); ++i) {
        ++bytes;

        while (bytes < text.size() &&
               (static_cast<unsigned char>(text[bytes]) & 0xC0) == 0x80) {
          ++bytes;
        }
      }

      return text.substr(0, bytes);
    }

  } // namespace

  TextCache::~TextCache() { clear(); }

  TextTexture TextCache::texture(SDL_Renderer* renderer,
                                 const std::string& font_key, int raster_size,
                                 const std::string& text) {
    if (text.empty()) {
      return {};
    }

    FontEntry& font_entry = m_fonts[FontKey{font_key, raster_size}];
    font_entry.used = true;

    auto [entry, inserted] =
        m_textures.try_emplace(TextKey{font_key, raster_size, text});
    entry->second.used = true;

    if (inserted) {
      if (TTF_Font* font = open_font(font_entry, font_key, raster_size)) {
        entry->second.texture = render_text(renderer, font, text);
      }
    }

    return entry->second.texture;
  }

  void TextCache::sweep() noexcept {
    std::erase_if(m_textures, [](auto& item) {
      TextEntry& entry = item.second;

      if (entry.used) {
        entry.used = false;
        return false;
      }

      if (entry.texture.texture) {
        SDL_DestroyTexture(entry.texture.texture);
      }

      return true;
    });

    std::erase_if(m_fonts, [](auto& item) {
      FontEntry& entry = item.second;

      if (entry.used) {
        entry.used = false;
        return false;
      }

      if (entry.font) {
        TTF_CloseFont(entry.font);
      }

      return true;
    });
  }

  void TextCache::clear() noexcept {
    for (auto& [key, entry] : m_textures) {
      if (entry.texture.texture) {
        SDL_DestroyTexture(entry.texture.texture);
      }
    }

    m_textures.clear();

    for (auto& [key, entry] : m_fonts) {
      if (entry.font) {
        TTF_CloseFont(entry.font);
      }
    }

    m_fonts.clear();
  }

  TTF_Font* TextCache::open_font(FontEntry& entry, const std::string& font_key,
                                 int raster_size) {
    if (!entry.opened) {
      entry.opened = true;

      if (const FontResource* resource = find_font_resource(font_key)) {
        entry.font = TTF_OpenFont(resource->path.data(), raster_size);
      }
    }

    return entry.font;
  }

  TextTexture TextCache::render_text(SDL_Renderer* renderer, TTF_Font* font,
                                     const std::string& text) {
    const std::string visible =
        fit_to_width(font, text, k_max_text_texture_width);

    if (visible.empty()) {
      return {};
    }

    const SDL_Color white{255, 255, 255, 255};
    const SurfacePtr surface(
        TTF_RenderUTF8_Blended(font, visible.c_str(), white), &SDL_FreeSurface);

    if (!surface) {
      return {};
    }

    SDL_Texture* texture =
        SDL_CreateTextureFromSurface(renderer, surface.get());

    if (!texture) {
      return {};
    }

    SDL_SetTextureScaleMode(texture, SDL_ScaleModeLinear);

    return TextTexture{texture, surface->w, surface->h};
  }

} // namespace prune
