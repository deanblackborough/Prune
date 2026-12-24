#include <catch2/catch_test_macros.hpp>

#include <SDL2/SDL.h>

#include "prune/core/defaults.hpp"
#include "prune/core/idle_throttle.hpp"
#include "prune/core/input.hpp"

using namespace prune;

namespace {

  [[nodiscard]] SDL_Event key_event(Uint32 type, SDL_Scancode scancode) {
    SDL_Event event{};
    event.type = type;
    event.key.keysym.scancode = scancode;
    return event;
  }

  [[nodiscard]] SDL_Event mouse_event(Uint32 type, Uint8 button) {
    SDL_Event event{};
    event.type = type;
    event.button.button = button;
    return event;
  }

} // namespace

TEST_CASE("a busy frame never waits", "[idle]") {
  IdleThrottle throttle;
  throttle.note_activity(0.0);

  CHECK(throttle.wait_ms(100.0, true) == 0);
  CHECK(throttle.wait_ms(0.0, true) == 0);
}

TEST_CASE("the loop keeps full rate for a moment after the last activity",
          "[idle]") {
  IdleThrottle throttle;
  throttle.note_activity(10.0);

  CHECK(throttle.wait_ms(10.0, false) == 0);
  CHECK(throttle.wait_ms(10.0 + k_idle_grace_seconds * 0.5, false) == 0);
  CHECK(throttle.wait_ms(10.0 + k_idle_grace_seconds - 0.001, false) == 0);
}

TEST_CASE("a quiet frame waits for the idle interval once the grace has passed",
          "[idle]") {
  IdleThrottle throttle;
  throttle.note_activity(10.0);

  CHECK(throttle.wait_ms(10.0 + k_idle_grace_seconds, false) ==
        k_idle_frame_interval_ms);
  CHECK(throttle.wait_ms(10.0 + k_idle_grace_seconds + 60.0, false) ==
        k_idle_frame_interval_ms);
}

TEST_CASE("new activity starts the grace again", "[idle]") {
  IdleThrottle throttle;
  throttle.note_activity(0.0);
  REQUIRE(throttle.wait_ms(5.0, false) == k_idle_frame_interval_ms);

  throttle.note_activity(5.0);

  CHECK(throttle.wait_ms(5.2, false) == 0);
  CHECK(throttle.wait_ms(5.0 + k_idle_grace_seconds, false) ==
        k_idle_frame_interval_ms);
}

TEST_CASE("a busy frame does not extend the grace", "[idle]") {
  IdleThrottle throttle;
  throttle.note_activity(0.0);

  CHECK(throttle.wait_ms(30.0, true) == 0);
  CHECK(throttle.wait_ms(30.1, false) == k_idle_frame_interval_ms);
}

TEST_CASE("a clock that steps backwards is treated as activity", "[idle]") {
  IdleThrottle throttle;
  throttle.note_activity(50.0);

  CHECK(throttle.wait_ms(49.0, false) == 0);
}

TEST_CASE("the idle interval is slow enough to matter and fast enough to feel "
          "live",
          "[idle]") {
  CHECK(k_idle_frame_interval_ms >= 50);
  CHECK(k_idle_frame_interval_ms <= 250);
  CHECK(k_idle_grace_seconds >= 0.5);
}

TEST_CASE("input is not held until a key or button goes down",
          "[idle][input]") {
  Input input;
  CHECK_FALSE(input.any_input_held());

  const SDL_Event down = key_event(SDL_KEYDOWN, SDL_SCANCODE_D);
  const SDL_Event up = key_event(SDL_KEYUP, SDL_SCANCODE_D);

  input.process_event(down);
  CHECK(input.any_input_held());

  input.begin_frame();
  CHECK(input.any_input_held());

  input.process_event(up);
  CHECK_FALSE(input.any_input_held());
}

TEST_CASE("a held mouse button counts as held input", "[idle][input]") {
  Input input;

  const SDL_Event down = mouse_event(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT);
  const SDL_Event up = mouse_event(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT);

  input.process_event(down);
  CHECK(input.any_input_held());

  input.process_event(up);
  CHECK_FALSE(input.any_input_held());
}

TEST_CASE("input stays held until every key and button is released",
          "[idle][input]") {
  Input input;

  input.process_event(key_event(SDL_KEYDOWN, SDL_SCANCODE_A));
  input.process_event(key_event(SDL_KEYDOWN, SDL_SCANCODE_D));
  input.process_event(mouse_event(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT));

  input.process_event(key_event(SDL_KEYUP, SDL_SCANCODE_A));
  CHECK(input.any_input_held());

  input.process_event(key_event(SDL_KEYUP, SDL_SCANCODE_D));
  CHECK(input.any_input_held());

  input.process_event(mouse_event(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT));
  CHECK_FALSE(input.any_input_held());
}

TEST_CASE("mouse movement and wheel alone are not held input",
          "[idle][input]") {
  Input input;

  SDL_Event motion{};
  motion.type = SDL_MOUSEMOTION;
  motion.motion.x = 10;
  motion.motion.y = 20;
  input.process_event(motion);

  SDL_Event wheel{};
  wheel.type = SDL_MOUSEWHEEL;
  input.process_event(wheel);

  CHECK_FALSE(input.any_input_held());
}
