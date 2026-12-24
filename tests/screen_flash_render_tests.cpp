#include <cstdint>

#include <SDL2/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include "prune/editor/grid_options.hpp"
#include "prune/scene/game_object.hpp"
#include "prune/scene/platformer/platformer_scene.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/scene_camera.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/scene_renderer.hpp"
#include "prune/scene/scene_state.hpp"

namespace {

  using namespace prune;

  constexpr int k_size = 64;
  constexpr SDL_Point k_empty_pixel{20, 20};
  constexpr SDL_Point k_world_pixel{44, 44};
  constexpr SDL_Point k_hud_pixel{8, 8};

  struct Pixel {
    int red = 0;
    int green = 0;
    int blue = 0;
  };

  class RenderedScene {
  public:
    RenderedScene() {
      m_surface = SDL_CreateRGBSurfaceWithFormat(0, k_size, k_size, 32,
                                                 SDL_PIXELFORMAT_ARGB8888);
      REQUIRE(m_surface != nullptr);
      m_renderer = SDL_CreateSoftwareRenderer(m_surface);
      REQUIRE(m_renderer != nullptr);

      m_state.editor.viewport.width = k_size;
      m_state.editor.viewport.height = k_size;
      m_state.editor.scene_options.highlight_selected = false;

      m_state.world.objects.create_object(
          make_box(40.0f, 40.0f, 1.0f, 0.0f, 0.0f, false));
      m_state.world.objects.create_object(
          make_box(4.0f, 4.0f, 0.0f, 1.0f, 0.0f, true));
    }

    ~RenderedScene() {
      SDL_DestroyRenderer(m_renderer);
      SDL_FreeSurface(m_surface);
    }

    RenderedScene(const RenderedScene&) = delete;
    RenderedScene& operator=(const RenderedScene&) = delete;

    void flash(const FlashScreen& flash) {
      start_screen_flash(m_state.world.effects, flash, false);
    }

    void fade(const FadeScreen& fade) {
      start_screen_fade(m_state.world.effects, fade, false);
    }

    void shake(const ShakeScreen& shake) {
      start_screen_shake(m_state.world.effects, shake, false);
    }

    [[nodiscard]] const SceneEffects& effects() const {
      return m_state.world.effects;
    }

    void advance(float dt) { advance_effects(m_state.world.effects, dt); }

    void render() {
      SDL_SetRenderDrawColor(m_renderer, 80, 80, 80, 255);
      SDL_RenderClear(m_renderer);

      GridOptions grid_options{};
      grid_options.show_grid = false;
      PlatformerScene scene(k_size, k_size, grid_options);
      SceneCamera camera;
      camera.editor() = Camera{};
      camera.game() = Camera{};

      m_renderer_under_test.render(m_renderer, scene, m_state, camera,
                                   grid_options);
    }

    [[nodiscard]] SDL_BlendMode draw_blend_mode() const {
      SDL_BlendMode mode = SDL_BLENDMODE_INVALID;
      SDL_GetRenderDrawBlendMode(m_renderer, &mode);
      return mode;
    }

    [[nodiscard]] Pixel pixel_at(SDL_Point point) const {
      const SDL_Rect area{point.x, point.y, 1, 1};
      std::uint32_t value = 0;
      REQUIRE(SDL_RenderReadPixels(m_renderer, &area, SDL_PIXELFORMAT_ARGB8888,
                                   &value, sizeof(value)) == 0);

      return Pixel{static_cast<int>((value >> 16) & 0xff),
                   static_cast<int>((value >> 8) & 0xff),
                   static_cast<int>(value & 0xff)};
    }

  private:
    [[nodiscard]] static GameObject
    make_box(float x, float y, float red, float green, float blue, bool hud) {
      GameObject box;
      box.identity.name = hud ? "Hud" : "World";
      box.transform.x = x;
      box.transform.y = y;
      box.size.width = 8;
      box.size.height = 8;
      box.render.type = RenderType::Rectangle;
      box.render.rectangle.color[0] = red;
      box.render.rectangle.color[1] = green;
      box.render.rectangle.color[2] = blue;
      box.lifecycle.active = true;
      box.render.visible = true;

      if (hud) {
        set_render_anchor(box, RenderAnchor::Camera);
      }

      return box;
    }

    SDL_Surface* m_surface = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    SceneState m_state;
    SceneRenderer m_renderer_under_test;
  };

  void check_pixel(const Pixel& actual, int red, int green, int blue,
                   int tolerance = 0) {
    CHECK(std::abs(actual.red - red) <= tolerance);
    CHECK(std::abs(actual.green - green) <= tolerance);
    CHECK(std::abs(actual.blue - blue) <= tolerance);
  }

} // namespace

TEST_CASE("without a flash the world and the HUD draw as they are",
          "[render][flash]") {
  RenderedScene scene;
  scene.render();

  check_pixel(scene.pixel_at(k_empty_pixel), 80, 80, 80);
  check_pixel(scene.pixel_at(k_world_pixel), 255, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);
}

TEST_CASE("a flash covers the world but leaves the HUD above it by default",
          "[render][flash]") {
  RenderedScene scene;
  scene.flash(FlashScreen{.color = {0.0f, 0.0f, 0.0f},
                          .strength = 1.0f,
                          .seconds = 1.0f,
                          .cover_hud = false});
  scene.render();

  check_pixel(scene.pixel_at(k_empty_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_world_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);
}

TEST_CASE("a flash set to cover the HUD covers it too", "[render][flash]") {
  RenderedScene scene;
  scene.flash(FlashScreen{.color = {0.0f, 0.0f, 0.0f},
                          .strength = 1.0f,
                          .seconds = 1.0f,
                          .cover_hud = true});
  scene.render();

  check_pixel(scene.pixel_at(k_empty_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_world_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 0, 0);
}

TEST_CASE("a flash blends by its strength and restores the draw blend mode",
          "[render][flash]") {
  RenderedScene scene;
  scene.flash(FlashScreen{.color = {1.0f, 1.0f, 1.0f},
                          .strength = 0.5f,
                          .seconds = 1.0f,
                          .cover_hud = false});
  scene.render();

  check_pixel(scene.pixel_at(k_empty_pixel), 168, 168, 168, 2);
  check_pixel(scene.pixel_at(k_world_pixel), 255, 128, 128, 2);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);
  CHECK(scene.draw_blend_mode() == SDL_BLENDMODE_NONE);
}

TEST_CASE("a flash dims as it runs and draws nothing once it has finished",
          "[render][flash]") {
  RenderedScene scene;
  scene.flash(FlashScreen{.color = {0.0f, 0.0f, 0.0f},
                          .strength = 1.0f,
                          .seconds = 0.5f,
                          .cover_hud = true});

  scene.advance(0.25f);
  scene.render();
  check_pixel(scene.pixel_at(k_empty_pixel), 40, 40, 40, 2);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 128, 0, 2);

  scene.advance(1.0f);
  scene.render();
  check_pixel(scene.pixel_at(k_empty_pixel), 80, 80, 80);
  check_pixel(scene.pixel_at(k_world_pixel), 255, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);
}

TEST_CASE("a screen fade holds its last opacity after it has finished",
          "[render][screenfade]") {
  RenderedScene scene;
  scene.fade(FadeScreen{.color = {0.0f, 0.0f, 0.0f},
                        .from_alpha = 0.0f,
                        .to_alpha = 1.0f,
                        .seconds = 1.0f,
                        .cover_hud = false});

  scene.render();
  check_pixel(scene.pixel_at(k_empty_pixel), 80, 80, 80);
  check_pixel(scene.pixel_at(k_world_pixel), 255, 0, 0);

  scene.advance(0.5f);
  scene.render();
  check_pixel(scene.pixel_at(k_empty_pixel), 40, 40, 40, 2);
  check_pixel(scene.pixel_at(k_world_pixel), 128, 0, 0, 2);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);

  scene.advance(5.0f);
  scene.render();
  check_pixel(scene.pixel_at(k_empty_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_world_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);

  scene.advance(5.0f);
  scene.render();
  check_pixel(scene.pixel_at(k_world_pixel), 0, 0, 0);
}

TEST_CASE("a screen fade set to cover the HUD covers it too",
          "[render][screenfade]") {
  RenderedScene scene;
  scene.fade(FadeScreen{.color = {0.0f, 0.0f, 0.0f},
                        .from_alpha = 1.0f,
                        .to_alpha = 1.0f,
                        .seconds = 1.0f,
                        .cover_hud = true});
  scene.render();

  check_pixel(scene.pixel_at(k_world_pixel), 0, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 0, 0);
  CHECK(scene.draw_blend_mode() == SDL_BLENDMODE_NONE);
}

TEST_CASE("a flash draws over a screen fade, and each follows its own HUD "
          "setting",
          "[render][screenfade][flash]") {
  RenderedScene scene;
  scene.fade(FadeScreen{.color = {0.0f, 0.0f, 0.0f},
                        .from_alpha = 1.0f,
                        .to_alpha = 1.0f,
                        .seconds = 1.0f,
                        .cover_hud = false});
  scene.flash(FlashScreen{.color = {1.0f, 1.0f, 1.0f},
                          .strength = 0.5f,
                          .seconds = 1.0f,
                          .cover_hud = true});
  scene.render();

  check_pixel(scene.pixel_at(k_empty_pixel), 128, 128, 128, 2);
  check_pixel(scene.pixel_at(k_hud_pixel), 128, 255, 128, 2);
}

TEST_CASE("a shake moves the world and leaves the HUD where it is",
          "[render][shake]") {
  constexpr SDL_Point shaken_world_pixel{52, 46};

  RenderedScene scene;
  scene.shake(ShakeScreen{.strength = 8.0f, .seconds = 1.0f});
  scene.render();

  check_pixel(scene.pixel_at(k_world_pixel), 80, 80, 80);
  check_pixel(scene.pixel_at(shaken_world_pixel), 255, 0, 0);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);
}

TEST_CASE("a finished shake draws the world back in place", "[render][shake]") {
  constexpr SDL_Point shaken_world_pixel{52, 46};

  RenderedScene scene;
  scene.shake(ShakeScreen{.strength = 8.0f, .seconds = 0.5f});
  scene.advance(2.0f);
  scene.render();

  check_pixel(scene.pixel_at(k_world_pixel), 255, 0, 0);
  check_pixel(scene.pixel_at(shaken_world_pixel), 80, 80, 80);
  check_pixel(scene.pixel_at(k_hud_pixel), 0, 255, 0);
}

TEST_CASE("drawing a shake does not advance it", "[render][shake]") {
  RenderedScene scene;
  scene.shake(ShakeScreen{.strength = 8.0f, .seconds = 1.0f});

  scene.render();
  scene.render();
  scene.render();

  REQUIRE(scene.effects().shake.has_value());
  CHECK(scene.effects().shake->elapsed == 0.0f);
}
