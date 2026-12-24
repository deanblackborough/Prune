#pragma once

#include "prune/core/idle_throttle.hpp"
#include "prune/core/input.hpp"
#include "prune/core/window.hpp"
#include "prune/editor/grid_options.hpp"

#include <memory>
#include <string>

namespace prune {

  class AudioSystem;
  class Time;
  class Scene;
  class Ui;

  struct AppConfig {
    WindowConfig window{};
    float fixed_timestep = 1.0f / 60.0f;
  };

  class App {
  public:
    explicit App(const AppConfig& config);

    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    void run();

    [[nodiscard]] Input& input() noexcept { return *m_input; }

    [[nodiscard]] const Input& input() const noexcept { return *m_input; }

  private:
    static void init_sdl();

    static void shutdown_sdl();

    void process_events(int wait_ms);

    [[nodiscard]] bool needs_full_frame_rate() const;

    void handle_event(const SDL_Event& event);

    void update(float dt);

    void render();

    void init_audio();

    void load_sound(const std::string& name);

    void dispatch_scene_events();

    void init_imgui();

    void shutdown_imgui();

    void begin_imgui_frame();

    std::unique_ptr<Window> m_window;
    std::unique_ptr<AudioSystem> m_audio;
    std::unique_ptr<Time> m_time;
    std::unique_ptr<Input> m_input;
    GridOptions m_grid_options;

    std::unique_ptr<Scene> m_scene;
    std::unique_ptr<Ui> m_ui;

    float m_fixed_timestep = 1.0f / 60.0f;
    float m_accumulator = 0.0f;
    IdleThrottle m_idle_throttle;
    bool m_full_frame_rate = true;
    bool m_running = false;
  };

} // namespace prune
