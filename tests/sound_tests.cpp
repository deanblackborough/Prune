#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "prune/core/defaults.hpp"
#include "prune/resources/sounds.hpp"
#include "prune/scene/reaction_executor.hpp"
#include "prune/scene/reactions.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/sound_requests.hpp"

using namespace prune;

TEST_CASE("sound names are wav file names with plain characters",
          "[sound][resource]") {
  CHECK(is_valid_sound_name("jump.wav"));
  CHECK(is_valid_sound_name("Big Boom 2.WAV"));
  CHECK(is_valid_sound_name("a-b_c.wav"));

  CHECK_FALSE(is_valid_sound_name(""));
  CHECK_FALSE(is_valid_sound_name("jump"));
  CHECK_FALSE(is_valid_sound_name("jump.mp3"));
  CHECK_FALSE(is_valid_sound_name(".wav"));
  CHECK_FALSE(is_valid_sound_name(".hidden.wav"));
  CHECK_FALSE(is_valid_sound_name("../jump.wav"));
  CHECK_FALSE(is_valid_sound_name("jump..wav"));
  CHECK_FALSE(is_valid_sound_name("folder/jump.wav"));
  CHECK_FALSE(is_valid_sound_name("folder\\jump.wav"));
  CHECK_FALSE(is_valid_sound_name("C:jump.wav"));
  CHECK_FALSE(is_valid_sound_name("two\nlines.wav"));

  const std::string longest =
      std::string(k_max_sound_name_length - 4, 'a') + ".wav";
  CHECK(is_valid_sound_name(longest));
  CHECK_FALSE(is_valid_sound_name("a" + longest));
}

TEST_CASE("a sound path is the sound folder plus the name",
          "[sound][resource]") {
  CHECK(sound_path("jump.wav") == "assets/sound-effects/jump.wav");
  CHECK(sound_path("../jump.wav").empty());
  CHECK(sound_path("").empty());
}

TEST_CASE("the default sounds are valid names", "[sound][resource]") {
  CHECK(is_valid_sound_name(sound_names::shoot));
  CHECK(is_valid_sound_name(sound_names::jump));
  CHECK(is_valid_sound_name(sound_names::explosion));
}

TEST_CASE("sounds are listed from a folder, wav files only, sorted",
          "[sound][resource]") {
  namespace fs = std::filesystem;

  const fs::path folder = fs::temp_directory_path() / "prune_sound_list_test";
  fs::remove_all(folder);
  fs::create_directories(folder / "nested.wav");

  const auto touch = [&](const char* name) {
    std::ofstream(folder / name) << "x";
  };

  touch("jump.wav");
  touch("Boom.WAV");
  touch("notes.txt");
  touch("music.mp3");
  touch(".hidden.wav");

  const SoundListing listing = list_sounds(folder);
  const std::vector<std::string> expected{"Boom.WAV", "jump.wav"};
  CHECK(listing.names == expected);
  CHECK_FALSE(listing.error);

  fs::remove_all(folder);
}

TEST_CASE("listing sounds in a missing folder reports the error",
          "[sound][resource]") {
  const SoundListing listing =
      list_sounds(std::filesystem::path("no_such_sound_folder_for_prune"));

  CHECK(listing.names.empty());
  CHECK(listing.error == std::errc::no_such_file_or_directory);
}

TEST_CASE("the sound request queue keeps names in order and ignores empty ones",
          "[sound][queue]") {
  SoundRequestQueue queue;
  CHECK(queue.pending().empty());

  queue.request("jump.wav");
  queue.request("");
  queue.request("shoot.wav");

  REQUIRE(queue.pending().size() == 2);
  CHECK(queue.pending()[0] == "jump.wav");
  CHECK(queue.pending()[1] == "shoot.wav");

  queue.clear();
  CHECK(queue.pending().empty());
}

TEST_CASE("a play sound reaction asks for its sound and touches nothing else",
          "[sound][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects}, Reaction{PlaySound{"jump.wav"}},
                 k_invalid_game_object_id, false);

  REQUIRE(sounds.pending().size() == 1);
  CHECK(sounds.pending()[0] == "jump.wav");
  CHECK(effects == SceneEffects{});

  apply_reaction({effects, sounds, objects}, Reaction{PlaySound{"shoot.wav"}},
                 k_invalid_game_object_id, true);
  CHECK(sounds.pending().size() == 2);
  CHECK(effects == SceneEffects{});
}

TEST_CASE("a play sound reaction with no sound chosen is silent",
          "[sound][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects}, Reaction{PlaySound{}},
                 k_invalid_game_object_id, false);

  CHECK(sounds.pending().empty());
}

TEST_CASE("a fade reaction asks for no sound", "[sound][reaction]") {
  SceneEffects effects;
  SoundRequestQueue sounds;
  GameObjectManager objects;

  apply_reaction({effects, sounds, objects}, Reaction{FadeBackground{}},
                 k_invalid_game_object_id, false);

  CHECK(sounds.pending().empty());
}

TEST_CASE("play sound is a reaction kind with an empty default",
          "[sound][reaction]") {
  const std::optional<Reaction> made = make_default_reaction("play_sound");

  REQUIRE(made.has_value());
  REQUIRE(std::holds_alternative<PlaySound>(*made));
  CHECK(std::get<PlaySound>(*made).name.empty());
  CHECK(reaction_kind_id(*made) == "play_sound");
  CHECK(reaction_label(*made) == "Play sound");
}
