#include <algorithm>
#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include "prune/core/defaults.hpp"
#include "prune/core/input.hpp"
#include "prune/editor/editor_actions.hpp"
#include "prune/editor/grid_options.hpp"
#include "prune/editor/tools/transform_gizmo.hpp"
#include "prune/resources/fonts.hpp"
#include "prune/scene/artillery/artillery_events.hpp"
#include "prune/scene/artillery/artillery_ids.hpp"
#include "prune/scene/artillery/artillery_scene.hpp"
#include "prune/scene/object_concept.hpp"
#include "prune/scene/object_state.hpp"
#include "prune/scene/platformer/platformer_events.hpp"
#include "prune/scene/platformer/platformer_factory.hpp"
#include "prune/scene/platformer/platformer_scene.hpp"
#include "prune/scene/platformer/platformer_serializer.hpp"
#include "prune/scene/platformer/platformer_states.hpp"
#include "prune/scene/scene_effects.hpp"
#include "prune/scene/scene_event.hpp"
#include "prune/scene/scene_event_descriptors.hpp"
#include "prune/scene/simple_shooter/simple_shooter_concepts.hpp"
#include "prune/scene/simple_shooter/simple_shooter_events.hpp"
#include "prune/scene/simple_shooter/simple_shooter_ids.hpp"
#include "prune/scene/simple_shooter/simple_shooter_scene.hpp"
#include "prune/scene/sprite_sheet_layout.hpp"
#include "prune/scene/text_factory.hpp"
#include "prune/scene/world_scene.hpp"

namespace prune {

  using Catch::Approx;

  namespace {

    // A minimal, ImGui-free WorldScene subclass used only to exercise the
    // authoring contract (commands, undo/redo, dirty, save/load) without any
    // scene-specific gameplay behaviour. It owns one tiny "setting" so the
    // generic SceneSettingsChange path can be driven directly, bypassing the
    // ImGui widgets that normally arm it.
    class AuthoringTestScene final : public WorldScene {
    public:
      explicit AuthoringTestScene(GridOptions& grid_options) noexcept
          : WorldScene(grid_options) {}

      void on_exit() override {}
      void new_scene() override {}

      [[nodiscard]] std::string_view
      default_file_path() const noexcept override {
        return m_file_path;
      }
      [[nodiscard]] std::string_view scene_type_id() const noexcept override {
        return "authoring_test";
      }
      [[nodiscard]] std::string_view scene_name() const noexcept override {
        return "Authoring Test";
      }
      [[nodiscard]] float setting_value() const noexcept {
        return m_setting_value;
      }
      void set_setting_value_live(float value) noexcept {
        m_setting_value = value;
      }
      void frame_on_next_viewport() noexcept { request_camera_framing(); }
      [[nodiscard]] GameObjectId add_text() {
        return add_text_at_view_center();
      }
      [[nodiscard]] SceneBackground& background() noexcept {
        return m_state.background;
      }
      [[nodiscard]] SpriteSheetLibrary& sprite_sheets() noexcept {
        return m_state.sprite_sheets;
      }
      [[nodiscard]] EventBindingLibrary& event_bindings() noexcept {
        return m_state.event_bindings;
      }
      [[nodiscard]] const SceneEffects& effects() const noexcept {
        return m_state.world.effects;
      }
      void emit_on_update(std::string id,
                          SceneEventKind kind = SceneEventKind::Event) {
        m_emit_on_update = std::move(id);
        m_emit_kind = kind;
      }

      [[nodiscard]] static YAML::Node settings_snapshot(float value) {
        YAML::Node node;
        node["value"] = value;
        return node;
      }

    protected:
      void update_runtime(WorldState& world, float, const Input&,
                          bool) override {
        if (!m_emit_on_update.empty()) {
          world.events.emit(m_emit_on_update, k_invalid_game_object_id,
                            m_emit_kind);
        }
      }
      void restart_runtime() override {}
      void establish_game_camera() override { frame_editor_camera(); }

      void save_scene_data(YAML::Node& root) const override {
        root["authoring_test"]["value"] = m_setting_value;
      }

      [[nodiscard]] bool load_scene_data(const YAML::Node& root,
                                         std::string&) override {
        const YAML::Node section = root["authoring_test"];
        if (section && section["value"]) {
          m_setting_value = section["value"].as<float>();
        }
        return true;
      }

      [[nodiscard]] bool restore_loaded_scene(SceneState& state,
                                              std::string&) override {
        capture_authored_baseline(state.world.objects);
        return true;
      }

      void apply_scene_settings_snapshot(const YAML::Node& node) override {
        if (node["value"]) {
          m_setting_value = node["value"].as<float>();
        }
      }

    private:
      float m_setting_value = 0.0f;
      std::string m_emit_on_update;
      SceneEventKind m_emit_kind = SceneEventKind::Event;
      std::string m_file_path = "authoring_test_scene.yaml";
    };

    [[nodiscard]] GameObject make_test_object(std::string_view name, float x,
                                              float y) {
      GameObject object{};
      object.identity.name = std::string(name);
      object.transform.x = x;
      object.transform.y = y;
      object.size.width = 16;
      object.size.height = 16;
      return object;
    }

    [[nodiscard]] GameObjectId create_authored_object(AuthoringTestScene& scene,
                                                      std::string_view name,
                                                      float x, float y) {
      const GameObject object = make_test_object(name, x, y);
      const GameObjectId id = scene.get_object_manager().create_object(object);
      const GameObject* created = scene.get_object_manager().get_by_id(id);
      REQUIRE(created != nullptr);
      scene.record_editor_command(make_object_create(*created, "create"));
      return id;
    }

    [[nodiscard]] Camera frame_in_stage(AuthoringTestScene& scene, int width,
                                        int height) {
      scene.frame_on_next_viewport();

      SceneViewport stage{};
      stage.width = width;
      stage.height = height;
      scene.set_viewport(stage);

      const WorldSceneContext context = scene.world_scene_context();
      REQUIRE(context.available());
      return context.camera->editor();
    }

    struct TempFile {
      std::string path;

      explicit TempFile(std::string_view name)
          : path(std::string("authoring_contract_test_") + std::string(name) +
                 ".yaml") {}

      ~TempFile() { std::remove(path.c_str()); }
    };

    template <typename Edit>
    void edit_saved_scene(const std::string& path, Edit&& edit) {
      YAML::Node root = YAML::LoadFile(path);
      edit(root);

      std::ofstream out(path, std::ios::trunc);
      out << root;
    }

    [[nodiscard]] SceneBackground make_test_background() {
      SceneBackground background;
      background.image_key = "alignment-test";
      background.repeat_x = true;
      background.repeat_y = false;
      background.scale = 2.5f;
      background.offset_x = -128.0f;
      background.offset_y = 64.5f;
      background.smooth = true;
      return background;
    }

    void save_with_test_background(const std::string& path) {
      GridOptions grid_options{};
      AuthoringTestScene scene(grid_options);
      scene.new_scene();
      scene.on_enter();

      [[maybe_unused]] const GameObjectId id =
          create_authored_object(scene, "Box", 0.0f, 0.0f);
      scene.background() = make_test_background();

      std::string error;
      REQUIRE(scene.save_to_file(path, error));
    }

    [[nodiscard]] GameObject make_test_text() {
      GameObject text = text_factory::create_text();
      text.identity.name = "Greeting";
      text.transform.x = 24.0f;
      text.transform.y = 48.0f;
      text.size.width = 200;
      text.size.height = 40;
      text.render.z_index = 25;
      text.render.text.text = "H\xC3\xA9llo w\xC3\xB6rld \xE2\x82\xAC";
      text.render.text.font_key = "debug";
      text.render.text.size_px = 24;
      text.render.text.color[0] = 0.25f;
      text.render.text.color[1] = 0.5f;
      text.render.text.color[2] = 0.75f;
      return text;
    }

    [[nodiscard]] GameObjectId create_authored_text(WorldScene& scene,
                                                    const GameObject& text) {
      const GameObjectId id = scene.get_object_manager().create_object(text);
      const GameObject* created = scene.get_object_manager().get_by_id(id);
      REQUIRE(created != nullptr);
      scene.record_editor_command(make_object_create(*created, "create"));
      return id;
    }

    void check_text_object(const GameObject* actual,
                           const GameObject& expected) {
      REQUIRE(actual != nullptr);
      CHECK(actual->render.type == RenderType::Text);
      CHECK(actual->identity.name == expected.identity.name);
      CHECK(actual->semantics.concept_id == expected.semantics.concept_id);
      CHECK(actual->transform.x == expected.transform.x);
      CHECK(actual->transform.y == expected.transform.y);
      CHECK(actual->size.width == expected.size.width);
      CHECK(actual->size.height == expected.size.height);
      CHECK(actual->render.z_index == expected.render.z_index);
      CHECK(actual->render.text.text == expected.render.text.text);
      CHECK(actual->render.text.font_key == expected.render.text.font_key);
      CHECK(actual->render.text.size_px == expected.render.text.size_px);
      CHECK(actual->render.text.color[0] == expected.render.text.color[0]);
      CHECK(actual->render.text.color[1] == expected.render.text.color[1]);
      CHECK(actual->render.text.color[2] == expected.render.text.color[2]);
      CHECK_FALSE(actual->collision.solid);
    }

    void save_with_test_text(const std::string& path) {
      GridOptions grid_options{};
      AuthoringTestScene scene(grid_options);
      scene.new_scene();
      scene.on_enter();

      [[maybe_unused]] const GameObjectId id =
          create_authored_text(scene, make_test_text());

      std::string error;
      REQUIRE(scene.save_to_file(path, error));
    }

  } // namespace

  TEST_CASE("edit then runtime mutation then undo restores the authored value",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->transform.x = 50.0f;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("move", before, after));

    // Simulate runtime drift: the object moves during play without going
    // through a command.
    live->transform.x = 999.0f;

    REQUIRE(scene.undo_editor_command());

    const GameObject* restored = scene.get_object_manager().get_by_id(id);
    REQUIRE(restored != nullptr);
    CHECK(restored->transform.x == before.transform.x);
  }

  TEST_CASE("edit then runtime mutation then reset produces the authored value",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->transform.x = 50.0f;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("move", before, after));

    live->transform.x = 999.0f;

    scene.reset_runtime();

    const GameObject* reset = scene.get_object_manager().get_by_id(id);
    REQUIRE(reset != nullptr);
    CHECK(reset->transform.x == after.transform.x);
  }

  TEST_CASE("edit, save, mutate, undo, save round-trips correctly",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->transform.x = 50.0f;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("move", before, after));

    TempFile first_save("round_trip_1");
    std::string error;
    REQUIRE(scene.save_to_file(first_save.path, error));

    live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);
    live->transform.x = 999.0f;

    REQUIRE(scene.undo_editor_command());

    TempFile second_save("round_trip_2");
    REQUIRE(scene.save_to_file(second_save.path, error));

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(second_save.path, error));

    const GameObject* loaded_object = loaded.get_object_manager().get_by_id(id);
    REQUIRE(loaded_object != nullptr);
    CHECK(loaded_object->transform.x == before.transform.x);
  }

  TEST_CASE("create, undo, redo, reset", "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);
    CHECK(scene.get_object_manager().get_by_id(id) != nullptr);

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.get_object_manager().get_by_id(id) == nullptr);

    REQUIRE(scene.redo_editor_command());
    CHECK(scene.get_object_manager().get_by_id(id) != nullptr);

    scene.reset_runtime();
    CHECK(scene.get_object_manager().get_by_id(id) != nullptr);
  }

  TEST_CASE("delete, runtime continues, undo restores the object",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);
    const GameObject* existing = scene.get_object_manager().get_by_id(id);
    REQUIRE(existing != nullptr);
    const GameObject deleted_copy = *existing;

    scene.get_object_manager().remove_object(id);
    scene.record_editor_command(make_object_delete(deleted_copy, "delete"));
    CHECK(scene.get_object_manager().get_by_id(id) == nullptr);

    // "Runtime continues" — a few update ticks with nothing to undo yet.
    Input input;
    for (int i = 0; i < 3; ++i) {
      scene.update(1.0f / 60.0f, input);
    }

    REQUIRE(scene.undo_editor_command());
    const GameObject* restored = scene.get_object_manager().get_by_id(id);
    REQUIRE(restored != nullptr);
    CHECK(restored->transform.x == deleted_copy.transform.x);
  }

  TEST_CASE("multi-move then reset", "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id_a = create_authored_object(scene, "A", 0.0f, 0.0f);
    const GameObjectId id_b = create_authored_object(scene, "B", 100.0f, 0.0f);

    GameObject* a = scene.get_object_manager().get_by_id(id_a);
    GameObject* b = scene.get_object_manager().get_by_id(id_b);
    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);

    const std::vector<GameObject> before = {*a, *b};
    a->transform.x += 10.0f;
    b->transform.x += 10.0f;
    const std::vector<GameObject> after = {*a, *b};

    scene.record_editor_command(
        make_objects_change("multi-move", before, after));

    scene.reset_runtime();

    const GameObject* reset_a = scene.get_object_manager().get_by_id(id_a);
    const GameObject* reset_b = scene.get_object_manager().get_by_id(id_b);
    REQUIRE(reset_a != nullptr);
    REQUIRE(reset_b != nullptr);
    CHECK(reset_a->transform.x == 10.0f);
    CHECK(reset_b->transform.x == 110.0f);
  }

  TEST_CASE("z-index change, undo, save, load", "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->render.z_index = 7;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("z-index", before, after));

    REQUIRE(scene.undo_editor_command());

    TempFile save_file("z_index");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject* loaded_object = loaded.get_object_manager().get_by_id(id);
    REQUIRE(loaded_object != nullptr);
    CHECK(loaded_object->render.z_index == before.render.z_index);
  }

  TEST_CASE("rotation change, undo, redo, save, load", "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->transform.rotation_degrees = 37.5f;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("rotation", before, after));

    REQUIRE(scene.undo_editor_command());
    live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);
    CHECK(live->transform.rotation_degrees ==
          before.transform.rotation_degrees);

    REQUIRE(scene.redo_editor_command());

    TempFile save_file("rotation");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject* loaded_object = loaded.get_object_manager().get_by_id(id);
    REQUIRE(loaded_object != nullptr);
    CHECK(loaded_object->transform.rotation_degrees ==
          after.transform.rotation_degrees);
  }

  TEST_CASE("a scene file without rotation_degrees loads at zero rotation",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->transform.rotation_degrees = 37.5f;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("rotation", before, after));

    TempFile save_file("rotation_legacy");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    YAML::Node root = YAML::LoadFile(save_file.path);
    REQUIRE(root["objects"].size() == 1);
    for (auto object_node : root["objects"]) {
      REQUIRE(object_node["transform"]["rotation_degrees"]);
      object_node["transform"].remove("rotation_degrees");
    }
    YAML::Emitter emitter;
    emitter << root;
    {
      std::ofstream out(save_file.path, std::ios::trunc);
      out << emitter.c_str();
    }

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject* loaded_object = loaded.get_object_manager().get_by_id(id);
    REQUIRE(loaded_object != nullptr);
    CHECK(loaded_object->transform.rotation_degrees == 0.0f);
  }

  TEST_CASE("scene setting change marks dirty, undo, redo, save, load",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    // The generic scene serializer requires at least one persistable object
    // in the save file; this scenario is about the settings path, not
    // objects, so one throwaway object (saved once, up front) is enough to
    // satisfy that without the object creation itself affecting the dirty
    // checks below.
    [[maybe_unused]] const GameObjectId setup_id =
        create_authored_object(scene, "Box", 0.0f, 0.0f);
    std::string setup_error;
    TempFile setup_save("scene_setting_setup");
    REQUIRE(scene.save_to_file(setup_save.path, setup_error));
    CHECK_FALSE(scene.is_dirty());

    const YAML::Node before_snapshot =
        AuthoringTestScene::settings_snapshot(scene.setting_value());

    scene.set_setting_value_live(42.0f);

    const YAML::Node after_snapshot =
        AuthoringTestScene::settings_snapshot(scene.setting_value());

    scene.record_editor_command(make_scene_settings_change(
        "Change value", before_snapshot, after_snapshot));

    CHECK(scene.is_dirty());
    CHECK(scene.setting_value() == 42.0f);

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.setting_value() == 0.0f);

    REQUIRE(scene.redo_editor_command());
    CHECK(scene.setting_value() == 42.0f);

    TempFile save_file("scene_setting");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(loaded.setting_value() == 42.0f);
  }

  TEST_CASE("pause then save then load does not persist or restore a paused "
            "runtime",
            "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    [[maybe_unused]] const GameObjectId id =
        create_authored_object(scene, "Box", 10.0f, 20.0f);

    scene.play_runtime();
    CHECK_FALSE(scene.runtime_paused());

    scene.pause_runtime();
    CHECK(scene.runtime_paused());

    TempFile save_file("pause");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));

    // A freshly loaded scene starts stopped (paused), but that comes from
    // the normal load lifecycle, not from the paused state being persisted.
    // Playing it should behave like a fresh scene, not stay paused.
    loaded.play_runtime();
    CHECK_FALSE(loaded.runtime_paused());
  }

  TEST_CASE(
      "direct load without on_enter keeps its objects through save and stop",
      "[authoring]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    [[maybe_unused]] const GameObjectId id =
        create_authored_object(scene, "Box", 10.0f, 20.0f);

    TempFile save_file("direct_load_baseline");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));

    TempFile resaved_file("direct_load_resave");
    REQUIRE(loaded.save_to_file(resaved_file.path, error));

    AuthoringTestScene resaved(grid_options);
    REQUIRE(resaved.load_from_file(resaved_file.path, error));
    CHECK(resaved.get_object_manager().count() == 1);

    loaded.stop_runtime();
    CHECK(loaded.get_object_manager().count() == 1);
  }

  TEST_CASE("camera framing waits for a stage with area and fits rotated "
            "bounds",
            "[authoring][camera]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Beam", 0.0f, 176.0f);
    GameObject* beam = scene.get_object_manager().get_by_id(id);
    REQUIRE(beam != nullptr);
    beam->size.width = 400;
    beam->size.height = 16;
    beam->transform.rotation_degrees = 90.0f;

    const WorldSceneContext context = scene.world_scene_context();
    REQUIRE(context.available());
    const Camera before = context.camera->editor();

    scene.frame_on_next_viewport();
    scene.set_viewport({});
    CHECK(context.camera->editor().zoom == before.zoom);
    CHECK(context.camera->editor().x == before.x);

    SceneViewport stage{};
    stage.width = 1000;
    stage.height = 650;
    scene.set_viewport(stage);

    const Camera& framed = context.camera->editor();
    const RectF bounds = beam->bounds();
    const float visible_width = static_cast<float>(stage.width) / framed.zoom;
    const float visible_height = static_cast<float>(stage.height) / framed.zoom;

    CHECK(framed.x <= bounds.x);
    CHECK(framed.y <= bounds.y);
    CHECK(framed.x + visible_width >= bounds.x + bounds.width);
    CHECK(framed.y + visible_height >= bounds.y + bounds.height);

    const float panned_x = framed.x + 50.0f;
    context.camera->editor().x = panned_x;
    scene.set_viewport(stage);
    CHECK(context.camera->editor().x == panned_x);
  }

  TEST_CASE("camera framing zooms out far enough to show a wide scene",
            "[authoring][camera]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId near_id =
        create_authored_object(scene, "Near", 0.0f, 0.0f);
    const GameObjectId far_id =
        create_authored_object(scene, "Far", 2000.0f, 0.0f);

    const Camera framed = frame_in_stage(scene, 828, 600);

    CHECK(framed.zoom > 0.0f);
    CHECK(framed.zoom < 0.5f);

    const float visible_width = 828.0f / framed.zoom;
    for (const GameObjectId id : {near_id, far_id}) {
      const GameObject* object = scene.get_object_manager().get_by_id(id);
      REQUIRE(object != nullptr);
      const RectF bounds = object->bounds();
      CHECK(framed.x <= bounds.x);
      CHECK(framed.x + visible_width >= bounds.x + bounds.width);
    }
  }

  TEST_CASE("camera framing keeps half-step zoom for compact scenes",
            "[authoring][camera]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id =
        create_authored_object(scene, "Floor", 0.0f, 176.0f);
    GameObject* floor = scene.get_object_manager().get_by_id(id);
    REQUIRE(floor != nullptr);
    floor->size.width = 400;
    floor->size.height = 16;

    const Camera framed = frame_in_stage(scene, 1000, 650);

    CHECK(framed.zoom == 2.0f);
  }

  TEST_CASE("background settings round-trip through save and load",
            "[authoring][background]") {
    TempFile save_file("background_round_trip");
    save_with_test_background(save_file.path);

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    CHECK(loaded.background() == make_test_background());
  }

  TEST_CASE("a scene file without a background section loads as no background",
            "[authoring][background]") {
    TempFile save_file("background_missing_section");
    save_with_test_background(save_file.path);
    edit_saved_scene(save_file.path,
                     [](YAML::Node& root) { root.remove("background"); });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    loaded.background() = make_test_background();

    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    CHECK(loaded.background() == SceneBackground{});
  }

  TEST_CASE("an unknown background image key fails to load and leaves the "
            "scene untouched",
            "[authoring][background]") {
    TempFile save_file("background_unknown_key");
    save_with_test_background(save_file.path);
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      root["background"]["image_key"] = "no-such-image";
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    loaded.background().scale = 4.0f;

    std::string error;
    CHECK_FALSE(loaded.load_from_file(save_file.path, error));
    CHECK(error.find("background.image_key") != std::string::npos);
    CHECK(loaded.background().scale == 4.0f);
  }

  TEST_CASE("background scale is clamped on load and non-finite numbers are "
            "rejected",
            "[authoring][background]") {
    TempFile save_file("background_numbers");

    const auto load_with = [&](const char* key, const char* value,
                               SceneBackground& out, std::string& error) {
      save_with_test_background(save_file.path);
      edit_saved_scene(save_file.path, [&](YAML::Node& root) {
        root["background"][key] = std::string(value);
      });

      GridOptions grid_options{};
      AuthoringTestScene loaded(grid_options);
      const bool ok = loaded.load_from_file(save_file.path, error);
      out = loaded.background();
      return ok;
    };

    SceneBackground background;
    std::string error;

    REQUIRE(load_with("scale", "1000", background, error));
    CHECK(background.scale == k_max_background_scale);

    REQUIRE(load_with("scale", "0.0001", background, error));
    CHECK(background.scale == k_min_background_scale);

    CHECK_FALSE(load_with("scale", ".nan", background, error));
    CHECK(error.find("background.scale") != std::string::npos);

    CHECK_FALSE(load_with("offset_x", ".inf", background, error));
    CHECK(error.find("background.offset_x") != std::string::npos);

    CHECK_FALSE(load_with("offset_y", "-.inf", background, error));
    CHECK(error.find("background.offset_y") != std::string::npos);
  }

  TEST_CASE("loading a scene keeps session view options and reads "
            "highlight_selected",
            "[authoring][background]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    [[maybe_unused]] const GameObjectId id =
        create_authored_object(scene, "Box", 0.0f, 0.0f);
    scene.get_scene_options().highlight_selected = false;

    TempFile save_file("background_view_options");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    loaded.get_scene_options().debug_overlays.show_collision_bounds = true;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    CHECK_FALSE(loaded.get_scene_options().highlight_selected);
    CHECK(loaded.get_scene_options().debug_overlays.show_collision_bounds);
  }

  TEST_CASE("background change marks dirty, undo, redo, save, load",
            "[authoring][background]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    [[maybe_unused]] const GameObjectId id =
        create_authored_object(scene, "Box", 0.0f, 0.0f);

    TempFile setup_save("background_change_setup");
    std::string error;
    REQUIRE(scene.save_to_file(setup_save.path, error));
    CHECK_FALSE(scene.is_dirty());

    const SceneBackground before = scene.background();
    scene.background() = make_test_background();
    scene.record_editor_command(make_background_change(
        "Change background", before, scene.background()));

    CHECK(scene.is_dirty());
    CHECK(scene.background() == make_test_background());

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.background() == SceneBackground{});

    REQUIRE(scene.redo_editor_command());
    CHECK(scene.background() == make_test_background());

    TempFile redo_save("background_change_redo");
    REQUIRE(scene.save_to_file(redo_save.path, error));
    CHECK_FALSE(scene.is_dirty());

    AuthoringTestScene loaded(grid_options);
    REQUIRE(loaded.load_from_file(redo_save.path, error));
    CHECK(loaded.background() == make_test_background());

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.is_dirty());

    TempFile undo_save("background_change_undo");
    REQUIRE(scene.save_to_file(undo_save.path, error));

    AuthoringTestScene loaded_after_undo(grid_options);
    loaded_after_undo.background() = make_test_background();
    REQUIRE(loaded_after_undo.load_from_file(undo_save.path, error));
    CHECK(loaded_after_undo.background() == SceneBackground{});
  }

  TEST_CASE("the scene context exposes the live background for editing and "
            "undo",
            "[authoring][background]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const WorldSceneContext context = scene.world_scene_context();
    REQUIRE(context.background != nullptr);
    CHECK(context.background == &scene.background());

    const ConstWorldSceneContext& const_context =
        std::as_const(scene).world_scene_context();
    CHECK(const_context.background == &scene.background());

    const SceneBackground before = *context.background;
    context.background->image_key = "tile-pattern";
    context.background->offset_x = 12.0f;
    scene.record_editor_command(
        make_background_change("Change background image", before,
                               *context.background, "Tile pattern"));

    REQUIRE(scene.undo_editor_command());
    CHECK(*context.background == SceneBackground{});

    REQUIRE(scene.redo_editor_command());
    CHECK(context.background->image_key == "tile-pattern");
    CHECK(context.background->offset_x == 12.0f);
  }

  TEST_CASE("background undo and redo interleave with object commands in "
            "order and leave objects alone",
            "[authoring][background]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Box", 10.0f, 20.0f);

    const SceneBackground before = scene.background();
    scene.background() = make_test_background();
    scene.record_editor_command(make_background_change(
        "Change background", before, scene.background()));

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.background() == SceneBackground{});
    REQUIRE(scene.get_object_manager().get_by_id(id) != nullptr);

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.get_object_manager().get_by_id(id) == nullptr);
    CHECK(scene.background() == SceneBackground{});

    REQUIRE(scene.redo_editor_command());
    REQUIRE(scene.get_object_manager().get_by_id(id) != nullptr);
    CHECK(scene.background() == SceneBackground{});

    REQUIRE(scene.redo_editor_command());
    CHECK(scene.background() == make_test_background());
    CHECK(scene.get_object_manager().get_by_id(id) != nullptr);
  }

  TEST_CASE("background undo is refused while the scene is running and the "
            "background survives a runtime reset",
            "[authoring][background]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const SceneBackground before = scene.background();
    scene.background() = make_test_background();
    scene.record_editor_command(make_background_change(
        "Change background", before, scene.background()));

    scene.play_runtime();
    CHECK_FALSE(scene.undo_editor_command());
    CHECK(scene.background() == make_test_background());

    scene.stop_runtime();
    CHECK(scene.background() == make_test_background());

    scene.reset_runtime();
    scene.stop_runtime();
    CHECK(scene.background() == make_test_background());

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.background() == SceneBackground{});
  }

  TEMPLATE_TEST_CASE("a new scene clears the background",
                     "[authoring][background]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    TempFile save_file("background_new_scene");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      root["background"]["image_key"] = "tile-pattern";
    });
    REQUIRE(scene.load_from_file(save_file.path, error));

    scene.new_scene();
    REQUIRE(scene.save_to_file(save_file.path, error));

    const YAML::Node saved = YAML::LoadFile(save_file.path);
    REQUIRE(saved["background"]);
    CHECK(saved["background"]["image_key"].as<std::string>().empty());
  }

  TEST_CASE("the font registry holds the game and debug fonts",
            "[text][fonts]") {
    const FontResource* game = find_font_resource("game");
    const FontResource* debug = find_font_resource("debug");

    REQUIRE(game != nullptr);
    REQUIRE(debug != nullptr);
    CHECK_FALSE(game->path.empty());
    CHECK_FALSE(debug->path.empty());
    CHECK(game->path != debug->path);
    CHECK(find_font_resource("no-such-font") == nullptr);
    CHECK(find_font_resource(k_default_font_key) != nullptr);
  }

  TEST_CASE("text boxes get a larger size cap than other objects", "[text]") {
    const GameObject rectangle{};
    const GameObject text = text_factory::create_text();

    CHECK(k_max_object_size == 512);
    CHECK(k_max_text_box_size == 1024);
    CHECK(max_object_size(rectangle) == k_max_object_size);
    CHECK(max_object_size(text) == k_max_text_box_size);
  }

  TEST_CASE("a new text object starts with the documented defaults", "[text]") {
    const GameObject text = text_factory::create_text();

    CHECK(text.render.type == RenderType::Text);
    CHECK(text.render.visible);
    CHECK(text.render.z_index == 20);
    CHECK_FALSE(text.collision.solid);
    CHECK(text.semantics.concept_id == object_concepts::scene_text.id);
    CHECK(text.behaviour.id.empty());
    CHECK(text.render.text.text == k_default_text);
    CHECK(text.render.text.font_key == k_default_font_key);
    CHECK(text.render.text.size_px >= k_min_text_size);
    CHECK(text.render.text.size_px <= k_max_text_size);
    CHECK(text.size.width <= k_max_text_box_size);
    CHECK(text.size.height <= k_max_text_box_size);
  }

  TEST_CASE("adding text at the view centre selects a named text object",
            "[authoring][text]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = scene.add_text();
    REQUIRE(id != k_invalid_game_object_id);

    const GameObject* created = scene.get_object_manager().get_by_id(id);
    REQUIRE(created != nullptr);
    CHECK(created->render.type == RenderType::Text);
    CHECK(created->identity.name == "Text " + std::to_string(id));
    CHECK(created->semantics.concept_id == object_concepts::scene_text.id);

    const GameObject* selected =
        scene.selection().selected_object(scene.get_object_manager());
    REQUIRE(selected != nullptr);
    CHECK(selected->identity.id == id);
  }

  TEST_CASE("text settings round-trip through save and load, including "
            "non-ASCII text",
            "[authoring][text]") {
    TempFile save_file("text_round_trip");
    save_with_test_text(save_file.path);

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject expected = make_test_text();
    const GameObject* loaded_text = nullptr;
    for (const GameObject& object : loaded.get_object_manager().objects()) {
      if (object.render.type == RenderType::Text) {
        loaded_text = &object;
      }
    }

    check_text_object(loaded_text, expected);
  }

  TEST_CASE("an empty string is a valid text value", "[authoring][text]") {
    TempFile save_file("text_empty");
    save_with_test_text(save_file.path);
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      for (auto object_node : root["objects"]) {
        object_node["render"]["text"]["text"] = std::string();
      }
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    REQUIRE(loaded.get_object_manager().objects().size() == 1);
    CHECK(
        loaded.get_object_manager().objects().front().render.text.text.empty());
  }

  TEST_CASE("text values are clamped on load", "[authoring][text]") {
    TempFile save_file("text_clamp");

    const auto load_with = [&](auto&& edit, GameObject& out) {
      save_with_test_text(save_file.path);
      edit_saved_scene(save_file.path, [&](YAML::Node& root) {
        for (auto object_node : root["objects"]) {
          edit(object_node["render"]["text"]);
        }
      });

      GridOptions grid_options{};
      AuthoringTestScene loaded(grid_options);
      std::string error;
      const bool ok = loaded.load_from_file(save_file.path, error);
      if (ok) {
        out = loaded.get_object_manager().objects().front();
      }
      return ok;
    };

    GameObject loaded_text;

    REQUIRE(load_with([](YAML::Node text) { text["size_px"] = 100000; },
                      loaded_text));
    CHECK(loaded_text.render.text.size_px == k_max_text_size);

    REQUIRE(
        load_with([](YAML::Node text) { text["size_px"] = -3; }, loaded_text));
    CHECK(loaded_text.render.text.size_px == k_min_text_size);

    REQUIRE(load_with(
        [](YAML::Node text) {
          text["colour"][0] = 4.0f;
          text["colour"][1] = -2.0f;
        },
        loaded_text));
    CHECK(loaded_text.render.text.color[0] == 1.0f);
    CHECK(loaded_text.render.text.color[1] == 0.0f);
    CHECK(loaded_text.render.text.color[2] == 0.75f);
  }

  TEST_CASE("invalid text data fails to load and leaves the scene untouched",
            "[authoring][text]") {
    TempFile save_file("text_invalid");

    const auto load_with = [&](auto&& edit, std::string& error) {
      save_with_test_text(save_file.path);
      edit_saved_scene(save_file.path, [&](YAML::Node& root) {
        for (auto object_node : root["objects"]) {
          edit(object_node["render"]);
        }
      });

      GridOptions grid_options{};
      AuthoringTestScene loaded(grid_options);
      loaded.new_scene();
      loaded.on_enter();
      const GameObjectId existing =
          create_authored_object(loaded, "Existing", 0.0f, 0.0f);

      const bool ok = loaded.load_from_file(save_file.path, error);
      if (!ok) {
        CHECK(loaded.get_object_manager().objects().size() == 1);
        CHECK(loaded.get_object_manager().get_by_id(existing) != nullptr);
      }
      return ok;
    };

    std::string error;

    CHECK_FALSE(load_with(
        [](YAML::Node render) {
          render["text"]["font_key"] = std::string("no-such-font");
        },
        error));
    CHECK(error.find("text.font_key") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["text"].remove("font_key"); }, error));
    CHECK(error.find("text.font_key") != std::string::npos);

    CHECK_FALSE(
        load_with([](YAML::Node render) { render.remove("text"); }, error));
    CHECK(error.find("text") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["text"].remove("text"); }, error));
    CHECK(error.find("text.text") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["text"].remove("size_px"); }, error));
    CHECK(error.find("text.size_px") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) {
          render["text"]["text"] = std::string(k_max_text_length + 1, 'a');
        },
        error));
    CHECK(error.find("text.text") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) {
          render["text"]["text"] = std::string("line one\nline two");
        },
        error));
    CHECK(error.find("text.text") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["text"].remove("colour"); }, error));
    CHECK(error.find("text.colour") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["text"]["colour"].push_back(0.5f); },
        error));
    CHECK(error.find("text.colour") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) {
          render["text"]["colour"][1] = std::string(".nan");
        },
        error));
    CHECK(error.find("text.colour") != std::string::npos);
  }

  TEST_CASE("solid world-anchored text loads as solid", "[authoring][text]") {
    TempFile save_file("text_solid");
    GameObject expected = make_test_text();
    expected.collision.solid = true;

    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();
    const GameObjectId id = create_authored_text(scene, expected);

    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    AuthoringTestScene loaded(grid_options);
    loaded.new_scene();
    loaded.on_enter();
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject* text = loaded.get_object_manager().get_by_id(id);
    REQUIRE(text != nullptr);
    CHECK(text->render.type == RenderType::Text);
    CHECK(text->render.anchor == RenderAnchor::World);
    CHECK(text->collision.solid);
  }

  TEST_CASE("a string at the length limit still loads", "[authoring][text]") {
    TempFile save_file("text_at_limit");
    save_with_test_text(save_file.path);
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      for (auto object_node : root["objects"]) {
        object_node["render"]["text"]["text"] =
            std::string(k_max_text_length, 'a');
      }
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(
        loaded.get_object_manager().objects().front().render.text.text.size() ==
        k_max_text_length);
  }

  TEST_CASE("cloning a text object copies its visual", "[authoring][text]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_text(scene, make_test_text());
    scene.selection().select(scene.get_object_manager(), id);

    REQUIRE(clone_active_selected_object(scene, grid_options));

    const GameObject* clone =
        scene.selection().selected_object(scene.get_object_manager());
    REQUIRE(clone != nullptr);
    CHECK(clone->identity.id != id);

    GameObject expected = make_test_text();
    expected.identity.name = "Greeting Copy";
    expected.transform = clone->transform;
    check_text_object(clone, expected);
  }

  TEST_CASE("editing text then undo and redo restores each string",
            "[authoring][text]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_text(scene, make_test_text());

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject before = *live;
    live->render.text.text = "Coins: 3";
    live->render.text.size_px = 32;
    const GameObject after = *live;
    scene.record_editor_command(make_object_change("text", before, after));

    REQUIRE(scene.undo_editor_command());
    check_text_object(scene.get_object_manager().get_by_id(id), before);

    REQUIRE(scene.redo_editor_command());
    check_text_object(scene.get_object_manager().get_by_id(id), after);
  }

  TEMPLATE_TEST_CASE("a text object is described by the shared text concept",
                     "[authoring][text]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);

    const GameObject text = text_factory::create_text();
    const ObjectConcept described = scene.object_concept_for(text);

    CHECK(described.id == object_concepts::scene_text.id);
    CHECK(scene.object_is_selectable(text));
    CHECK(scene.object_is_editable(text));
  }

  TEMPLATE_TEST_CASE("every scene type offers text in its Add menu",
                     "[authoring][text]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);

    bool offered = false;
    for (const SceneCreationAction& action : scene.scene_creation_actions()) {
      if (action.id == "text") {
        offered = true;
        CHECK(action.label == "Text");
      }
    }

    CHECK(offered);
  }

  TEMPLATE_TEST_CASE("adding text from the Add menu creates a selected text "
                     "object that undo and redo handle",
                     "[authoring][text]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const std::size_t before_count =
        scene.get_object_manager().objects().size();

    REQUIRE(scene.execute_scene_creation_action("text"));
    CHECK(scene.get_object_manager().objects().size() == before_count + 1);

    const GameObject* created =
        scene.selection().selected_object(scene.get_object_manager());
    REQUIRE(created != nullptr);
    CHECK(created->render.type == RenderType::Text);
    CHECK(created->semantics.concept_id == object_concepts::scene_text.id);
    const GameObjectId id = created->identity.id;

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.get_object_manager().get_by_id(id) == nullptr);
    CHECK(scene.get_object_manager().objects().size() == before_count);

    REQUIRE(scene.redo_editor_command());
    const GameObject* restored = scene.get_object_manager().get_by_id(id);
    REQUIRE(restored != nullptr);
    CHECK(restored->render.type == RenderType::Text);
  }

  TEMPLATE_TEST_CASE("adding text is refused while the scene is running",
                     "[authoring][text]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const std::size_t before_count =
        scene.get_object_manager().objects().size();

    scene.play_runtime();
    CHECK_FALSE(scene.execute_scene_creation_action("text"));
    CHECK(scene.get_object_manager().objects().size() == before_count);
  }

  TEST_CASE("switching a text object to another render type and back keeps "
            "its string",
            "[authoring][text]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_text(scene, make_test_text());

    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);

    const GameObject text_state = *live;
    live->render.type = RenderType::Rectangle;
    const GameObject rectangle_state = *live;
    scene.record_editor_command(
        make_object_change("type", text_state, rectangle_state));

    live->render.type = RenderType::Text;
    const GameObject back_state = *live;
    scene.record_editor_command(
        make_object_change("type", rectangle_state, back_state));

    check_text_object(scene.get_object_manager().get_by_id(id), text_state);

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.get_object_manager().get_by_id(id)->render.type ==
          RenderType::Rectangle);

    REQUIRE(scene.redo_editor_command());
    check_text_object(scene.get_object_manager().get_by_id(id), text_state);
  }

  TEMPLATE_TEST_CASE("a text object survives play, stop, reset, save and load",
                     "[authoring][text]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObject expected = make_test_text();
    const GameObjectId id = create_authored_text(scene, expected);

    scene.play_runtime();
    Input input;
    for (int i = 0; i < 3; ++i) {
      scene.update(1.0f / 60.0f, input);
    }
    scene.stop_runtime();
    check_text_object(scene.get_object_manager().get_by_id(id), expected);

    scene.reset_runtime();
    scene.stop_runtime();
    check_text_object(scene.get_object_manager().get_by_id(id), expected);

    TempFile save_file("text_scene_types");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    TestType loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));
    check_text_object(loaded.get_object_manager().get_by_id(id), expected);
  }

  namespace {

    [[nodiscard]] GameObject make_hud_text() {
      GameObject text = make_test_text();
      text.identity.name = "Score";
      text.transform.x = 16.0f;
      text.transform.y = 12.0f;
      text.render.anchor = RenderAnchor::Camera;
      return text;
    }

    void check_hud_text(const GameObject* actual, const GameObject& expected) {
      check_text_object(actual, expected);
      REQUIRE(actual != nullptr);
      CHECK(actual->render.anchor == RenderAnchor::Camera);
    }

    void pin_editor_camera(WorldScene& scene) {
      const WorldSceneContext context = scene.world_scene_context();
      REQUIRE(context.available());
      context.camera->editor().x = 0.0f;
      context.camera->editor().y = 0.0f;
      context.camera->editor().zoom = 1.0f;
      context.camera->activate_editor();
    }

    void give_scene_a_view(WorldScene& scene) {
      SceneViewport viewport{};
      viewport.width = 800;
      viewport.height = 600;
      viewport.hovered = true;
      viewport.keyboard_input_enabled = true;
      scene.set_viewport(viewport);
      pin_editor_camera(scene);
    }

    void send_mouse_button(Input& input, Uint32 type, int x, int y) {
      SDL_Event event{};
      event.type = type;
      event.button.button = SDL_BUTTON_LEFT;
      event.button.x = x;
      event.button.y = y;
      input.process_event(event);
    }

    void send_mouse_move(Input& input, int x, int y, int dx, int dy) {
      SDL_Event event{};
      event.type = SDL_MOUSEMOTION;
      event.motion.x = x;
      event.motion.y = y;
      event.motion.xrel = dx;
      event.motion.yrel = dy;
      input.process_event(event);
    }

    void send_key(Input& input, Uint32 type, SDL_Scancode key) {
      SDL_Event event{};
      event.type = type;
      event.key.keysym.scancode = key;
      input.process_event(event);
    }

    void drag_with_mouse(WorldScene& scene, int from_x, int from_y, int to_x,
                         int to_y) {
      Input input;
      const float dt = 1.0f / 60.0f;

      input.begin_frame();
      send_mouse_move(input, from_x, from_y, 0, 0);
      scene.update_editor(dt, input);

      input.begin_frame();
      send_mouse_button(input, SDL_MOUSEBUTTONDOWN, from_x, from_y);
      scene.update_editor(dt, input);

      input.begin_frame();
      send_mouse_move(input, to_x, to_y, to_x - from_x, to_y - from_y);
      scene.update_editor(dt, input);

      input.begin_frame();
      send_mouse_button(input, SDL_MOUSEBUTTONUP, to_x, to_y);
      scene.update_editor(dt, input);

      input.begin_frame();
      scene.update_editor(dt, input);
    }

    void click_with_mouse(WorldScene& scene, int x, int y) {
      drag_with_mouse(scene, x, y, x, y);
    }

    [[nodiscard]] GameObject make_box(RenderAnchor anchor, float x, float y,
                                      int width, int height) {
      GameObject box = make_test_object("Box", x, y);
      box.size.width = width;
      box.size.height = height;
      box.render.anchor = anchor;
      return box;
    }

  } // namespace

  TEST_CASE("a camera anchor round-trips through save and load",
            "[authoring][anchor]") {
    TempFile save_file("anchor_round_trip");
    const GameObject expected = make_hud_text();

    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();
    const GameObjectId id = create_authored_text(scene, expected);

    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    const YAML::Node root = YAML::LoadFile(save_file.path);
    CHECK(root["objects"][0]["render"]["anchor"].as<std::string>() == "camera");

    AuthoringTestScene loaded(grid_options);
    loaded.new_scene();
    loaded.on_enter();
    REQUIRE(loaded.load_from_file(save_file.path, error));
    check_hud_text(loaded.get_object_manager().get_by_id(id), expected);
  }

  TEST_CASE("a scene file without an anchor loads as world and saves it",
            "[authoring][anchor]") {
    TempFile save_file("anchor_absent");
    save_with_test_text(save_file.path);

    CHECK(YAML::LoadFile(save_file.path)["objects"][0]["render"]["anchor"]
              .as<std::string>() == "world");

    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      for (auto object_node : root["objects"]) {
        object_node["render"].remove("anchor");
      }
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    loaded.new_scene();
    loaded.on_enter();
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const auto& objects = loaded.get_object_manager().objects();
    REQUIRE(objects.size() == 1);
    CHECK(objects.front().render.anchor == RenderAnchor::World);
  }

  TEST_CASE("an invalid anchor fails to load and leaves the scene untouched",
            "[authoring][anchor]") {
    TempFile save_file("anchor_invalid");

    const auto load_with = [&](auto&& edit, std::string& error) {
      GridOptions grid_options{};
      {
        AuthoringTestScene scene(grid_options);
        scene.new_scene();
        scene.on_enter();
        [[maybe_unused]] const GameObjectId id =
            create_authored_text(scene, make_hud_text());
        REQUIRE(scene.save_to_file(save_file.path, error));
      }

      edit_saved_scene(save_file.path, [&](YAML::Node& root) {
        for (auto object_node : root["objects"]) {
          edit(object_node);
        }
      });

      AuthoringTestScene loaded(grid_options);
      loaded.new_scene();
      loaded.on_enter();
      const GameObjectId existing =
          create_authored_object(loaded, "Existing", 0.0f, 0.0f);

      const bool ok = loaded.load_from_file(save_file.path, error);
      if (!ok) {
        CHECK(loaded.get_object_manager().objects().size() == 1);
        CHECK(loaded.get_object_manager().get_by_id(existing) != nullptr);
      }
      return ok;
    };

    std::string error;

    CHECK_FALSE(load_with(
        [](YAML::Node object) {
          object["render"]["anchor"] = std::string("screen");
        },
        error));
    CHECK(error.find("render.anchor") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node object) { object["collision"]["solid"] = true; }, error));
    CHECK(error.find("camera-anchored") != std::string::npos);

    CHECK(load_with(
        [](YAML::Node object) {
          object["render"]["anchor"] = std::string("world");
          object["collision"]["solid"] = true;
        },
        error));
  }

  TEST_CASE("switching the anchor clears solid, and undo and redo restore it",
            "[authoring][anchor]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_object(scene, "Wall", 10.0f, 20.0f);
    GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);
    live->collision.solid = true;

    const GameObject before = *live;
    set_render_anchor(*live, RenderAnchor::Camera);
    scene.record_editor_command(
        make_object_change("Change anchor", before, *live));

    CHECK(live->anchored_to_camera());
    CHECK_FALSE(live->collision.solid);
    CHECK(live->transform.x == 10.0f);
    CHECK(live->transform.y == 20.0f);

    REQUIRE(scene.undo_editor_command());
    live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);
    CHECK_FALSE(live->anchored_to_camera());
    CHECK(live->collision.solid);

    REQUIRE(scene.redo_editor_command());
    live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);
    CHECK(live->anchored_to_camera());
    CHECK_FALSE(live->collision.solid);
  }

  TEST_CASE("cloning a camera-anchored object keeps the anchor",
            "[authoring][anchor]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObjectId id = create_authored_text(scene, make_hud_text());
    scene.selection().select(scene.get_object_manager(), id);

    REQUIRE(clone_active_selected_object(scene, grid_options));

    const GameObject* clone =
        scene.selection().selected_object(scene.get_object_manager());
    REQUIRE(clone != nullptr);
    CHECK(clone->identity.id != id);
    CHECK(clone->anchored_to_camera());
  }

  TEST_CASE("camera framing ignores camera-anchored objects",
            "[authoring][anchor][camera]") {
    GridOptions grid_options{};

    AuthoringTestScene without_hud(grid_options);
    without_hud.new_scene();
    without_hud.on_enter();
    [[maybe_unused]] const GameObjectId far_a =
        create_authored_object(without_hud, "Far", 900.0f, 700.0f);
    const Camera expected = frame_in_stage(without_hud, 800, 600);

    AuthoringTestScene with_hud(grid_options);
    with_hud.new_scene();
    with_hud.on_enter();
    [[maybe_unused]] const GameObjectId far_b =
        create_authored_object(with_hud, "Far", 900.0f, 700.0f);
    [[maybe_unused]] const GameObjectId hud =
        create_authored_text(with_hud, make_hud_text());
    const Camera framed = frame_in_stage(with_hud, 800, 600);

    CHECK(framed.x == expected.x);
    CHECK(framed.y == expected.y);
    CHECK(framed.zoom == expected.zoom);
  }

  TEST_CASE("camera framing leaves the camera alone when only camera-anchored "
            "objects exist",
            "[authoring][anchor][camera]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();
    [[maybe_unused]] const GameObjectId hud =
        create_authored_text(scene, make_hud_text());

    const WorldSceneContext context = scene.world_scene_context();
    REQUIRE(context.available());
    const Camera before = context.camera->editor();

    const Camera framed = frame_in_stage(scene, 800, 600);

    CHECK(framed.x == before.x);
    CHECK(framed.y == before.y);
    CHECK(framed.zoom == before.zoom);
  }

  TEST_CASE("a camera-anchored object does not block a spawn position",
            "[authoring][anchor]") {
    GridOptions grid_options{};

    AuthoringTestScene empty(grid_options);
    empty.new_scene();
    empty.on_enter();
    const GameObjectId first = empty.add_text();
    const GameObject* placed = empty.get_object_manager().get_by_id(first);
    REQUIRE(placed != nullptr);
    const Transform free_position = placed->transform;

    const auto spawn_after = [&](RenderAnchor anchor) {
      AuthoringTestScene scene(grid_options);
      scene.new_scene();
      scene.on_enter();

      GameObject blocker = make_hud_text();
      blocker.render.anchor = anchor;
      blocker.transform = free_position;
      [[maybe_unused]] const GameObjectId blocker_id =
          create_authored_text(scene, blocker);

      const GameObjectId id = scene.add_text();
      const GameObject* spawned = scene.get_object_manager().get_by_id(id);
      REQUIRE(spawned != nullptr);
      return spawned->transform;
    };

    const Transform over_hud = spawn_after(RenderAnchor::Camera);
    CHECK(over_hud.x == free_position.x);
    CHECK(over_hud.y == free_position.y);

    const Transform over_world = spawn_after(RenderAnchor::World);
    CHECK((over_world.x != free_position.x || over_world.y != free_position.y));
  }

  TEST_CASE("clicking a camera-anchored object on the canvas does not pick it",
            "[authoring][anchor][interaction]") {
    GridOptions grid_options{};
    grid_options.snap_to_grid = false;
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();
    give_scene_a_view(scene);

    const GameObjectId world_id = scene.get_object_manager().create_object(
        make_box(RenderAnchor::World, 100.0f, 100.0f, 100, 40));
    const GameObjectId hud_id = scene.get_object_manager().create_object(
        make_box(RenderAnchor::Camera, 100.0f, 100.0f, 100, 40));

    scene.set_current_editor_tool(EditorTool::Move);
    click_with_mouse(scene, 150, 120);

    CHECK(scene.selection().is_selected(world_id));
    CHECK_FALSE(scene.selection().is_selected(hud_id));
  }

  TEST_CASE("a camera-anchored object cannot be dragged on the canvas",
            "[authoring][anchor][interaction]") {
    GridOptions grid_options{};
    grid_options.snap_to_grid = false;

    const auto drag_selected_body = [&](RenderAnchor anchor,
                                        std::size_t& command_count) {
      AuthoringTestScene scene(grid_options);
      scene.new_scene();
      scene.on_enter();
      give_scene_a_view(scene);

      const GameObjectId id = scene.get_object_manager().create_object(
          make_box(anchor, 100.0f, 100.0f, 100, 40));
      scene.selection().select(scene.get_object_manager(), id);
      scene.set_current_editor_tool(EditorTool::Move);

      drag_with_mouse(scene, 150, 120, 190, 150);

      command_count = scene.editor_command_history().count();
      return scene.get_object_manager().get_by_id(id)->transform;
    };

    std::size_t world_commands = 0;
    const Transform world =
        drag_selected_body(RenderAnchor::World, world_commands);
    CHECK(world.x == 140.0f);
    CHECK(world.y == 130.0f);
    CHECK(world_commands == 1);

    std::size_t hud_commands = 0;
    const Transform hud =
        drag_selected_body(RenderAnchor::Camera, hud_commands);
    CHECK(hud.x == 100.0f);
    CHECK(hud.y == 100.0f);
    CHECK(hud_commands == 0);
  }

  TEST_CASE("a camera-anchored object shows no scale or rotate handles that "
            "work",
            "[authoring][anchor][interaction]") {
    GridOptions grid_options{};
    grid_options.snap_to_grid = false;

    const auto drag_corner = [&](RenderAnchor anchor, EditorTool tool,
                                 std::size_t& command_count) {
      AuthoringTestScene scene(grid_options);
      scene.new_scene();
      scene.on_enter();
      give_scene_a_view(scene);

      const GameObjectId id = scene.get_object_manager().create_object(
          make_box(anchor, 100.0f, 100.0f, 100, 40));
      scene.selection().select(scene.get_object_manager(), id);
      scene.set_current_editor_tool(tool);

      const SDL_Rect outline =
          editor::tools::transform_gizmo::selected_outline_rect(
              SDL_Rect{100, 100, 100, 40});
      const SDL_Rect handle =
          tool == EditorTool::Scale
              ? editor::tools::transform_gizmo::scale_handle_rect(
                    outline,
                    editor::tools::transform_gizmo::ScaleHandle::BottomRight)
              : editor::tools::transform_gizmo::rotate_handle_rect(outline);
      const int x = handle.x + (handle.w / 2);
      const int y = handle.y + (handle.h / 2);

      drag_with_mouse(scene, x, y, x + 60, y + 60);

      command_count = scene.editor_command_history().count();
      return *scene.get_object_manager().get_by_id(id);
    };

    std::size_t commands = 0;

    const GameObject scaled_world =
        drag_corner(RenderAnchor::World, EditorTool::Scale, commands);
    CHECK(scaled_world.size.width != 100);
    CHECK(commands == 1);

    const GameObject scaled_hud =
        drag_corner(RenderAnchor::Camera, EditorTool::Scale, commands);
    CHECK(scaled_hud.size.width == 100);
    CHECK(scaled_hud.size.height == 40);
    CHECK(commands == 0);

    const GameObject rotated_world =
        drag_corner(RenderAnchor::World, EditorTool::Rotate, commands);
    CHECK(rotated_world.transform.rotation_degrees != 0.0f);
    CHECK(commands == 1);

    const GameObject rotated_hud =
        drag_corner(RenderAnchor::Camera, EditorTool::Rotate, commands);
    CHECK(rotated_hud.transform.rotation_degrees == 0.0f);
    CHECK(commands == 0);
  }

  TEST_CASE("nudge keys move a camera-anchored object in pixels",
            "[authoring][anchor][interaction]") {
    GridOptions grid_options{};
    grid_options.snap_to_grid = false;
    grid_options.nudge_step = 4;
    AuthoringTestScene scene(grid_options);
    scene.new_scene();
    scene.on_enter();
    give_scene_a_view(scene);

    const GameObjectId id = scene.get_object_manager().create_object(
        make_box(RenderAnchor::Camera, 100.0f, 100.0f, 100, 40));
    scene.selection().select(scene.get_object_manager(), id);

    Input input;
    input.begin_frame();
    send_key(input, SDL_KEYDOWN, SDL_SCANCODE_LCTRL);
    send_key(input, SDL_KEYDOWN, SDL_SCANCODE_RIGHT);
    scene.update_editor(1.0f / 60.0f, input);

    const GameObject* nudged = scene.get_object_manager().get_by_id(id);
    REQUIRE(nudged != nullptr);
    CHECK(nudged->transform.x == 104.0f);
    CHECK(nudged->transform.y == 100.0f);
    CHECK(scene.editor_command_history().count() == 1);
  }

  TEMPLATE_TEST_CASE("a camera-anchored text object survives play, stop, "
                     "reset, save and load",
                     "[authoring][anchor]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObject expected = make_hud_text();
    const GameObjectId id = create_authored_text(scene, expected);

    scene.play_runtime();
    Input input;
    for (int i = 0; i < 3; ++i) {
      scene.update(1.0f / 60.0f, input);
    }
    scene.stop_runtime();
    check_hud_text(scene.get_object_manager().get_by_id(id), expected);

    scene.reset_runtime();
    scene.stop_runtime();
    check_hud_text(scene.get_object_manager().get_by_id(id), expected);

    TempFile save_file("anchor_scene_types");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    TestType loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));
    check_hud_text(loaded.get_object_manager().get_by_id(id), expected);
  }

  namespace {

    [[nodiscard]] SpriteSheetLibrary make_test_sprite_sheets() {
      SpriteSheet kenney;
      kenney.name = "kenney";
      kenney.image = "monochrome_tilemap_transparent.png";
      kenney.width = 339;
      kenney.height = 339;
      kenney.cells_x = 20;
      kenney.cells_y = 20;
      kenney.gap = 1;
      kenney.sprites.push_back(SheetSprite{"hero-idle", 13, 1, 13, 1});
      kenney.sprites.push_back(SheetSprite{"hero-run", 13, 1, 13, 4});

      SpriteSheet small;
      small.name = "small";
      small.image = "small.png";
      small.width = 64;
      small.height = 32;
      small.cells_x = 4;
      small.cells_y = 2;
      small.gap = 0;
      small.sprites.push_back(SheetSprite{"all", 1, 1, 2, 4});

      SpriteSheetLibrary library;
      library.sheets.push_back(kenney);
      library.sheets.push_back(small);
      return library;
    }

    [[nodiscard]] GameObject make_test_sprite_sheet_object() {
      GameObject object = make_test_object("Sheet Box", 24.0f, 48.0f);
      object.render.type = RenderType::SpriteSheet;
      object.render.sprite_sheet.sheet = "kenney";
      object.render.sprite_sheet.sprite = "hero-run";
      object.render.sprite_sheet.frames_per_second = 12.5f;
      object.render.sprite_sheet.loop = false;
      object.render.sprite_sheet.flip_x = true;
      return object;
    }

    template <typename SceneT>
    [[nodiscard]] GameObjectId
    create_authored_sprite_sheet_object(SceneT& scene,
                                        const GameObject& object) {
      const GameObjectId id = scene.get_object_manager().create_object(object);
      const GameObject* created = scene.get_object_manager().get_by_id(id);
      REQUIRE(created != nullptr);
      scene.record_editor_command(make_object_create(*created, "create"));
      return id;
    }

    void check_sprite_sheet_object(const GameObject* object,
                                   const GameObject& expected) {
      REQUIRE(object != nullptr);
      CHECK(object->render.type == RenderType::SpriteSheet);
      CHECK(object->render.sprite_sheet.sheet ==
            expected.render.sprite_sheet.sheet);
      CHECK(object->render.sprite_sheet.sprite ==
            expected.render.sprite_sheet.sprite);
      CHECK(object->render.sprite_sheet.frames_per_second ==
            expected.render.sprite_sheet.frames_per_second);
      CHECK(object->render.sprite_sheet.loop ==
            expected.render.sprite_sheet.loop);
      CHECK(object->render.sprite_sheet.flip_x ==
            expected.render.sprite_sheet.flip_x);
    }

    void save_with_sprite_sheets(const std::string& path) {
      GridOptions grid_options{};
      AuthoringTestScene scene(grid_options);
      scene.new_scene();
      scene.on_enter();
      scene.sprite_sheets() = make_test_sprite_sheets();
      [[maybe_unused]] const GameObjectId id =
          create_authored_sprite_sheet_object(scene,
                                              make_test_sprite_sheet_object());

      std::string error;
      REQUIRE(scene.save_to_file(path, error));
    }

    constexpr const char* k_test_sheet_yaml = R"(
- name: kenney
  image: monochrome_tilemap_transparent.png
  width: 339
  height: 339
  cells_x: 20
  cells_y: 20
  gap: 1
  sprites:
    - name: idle
      from: {row: 1, col: 1}
      to: {row: 1, col: 1}
)";

  } // namespace

  TEST_CASE("sprite sheets round-trip through save and load",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheets_round_trip");
    save_with_sprite_sheets(save_file.path);

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    CHECK(loaded.sprite_sheets() == make_test_sprite_sheets());
  }

  TEST_CASE("sprite sheets are saved in a section beside the background",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheets_section");
    save_with_sprite_sheets(save_file.path);

    const YAML::Node saved = YAML::LoadFile(save_file.path);
    const YAML::Node sheets = saved["sprite_sheets"];
    REQUIRE(sheets.IsSequence());
    REQUIRE(sheets.size() == 2);

    CHECK(sheets[0]["name"].as<std::string>() == "kenney");
    CHECK(sheets[0]["image"].as<std::string>() ==
          "monochrome_tilemap_transparent.png");
    CHECK(sheets[0]["width"].as<int>() == 339);
    CHECK(sheets[0]["cells_x"].as<int>() == 20);
    CHECK(sheets[0]["gap"].as<int>() == 1);
    REQUIRE(sheets[0]["sprites"].size() == 2);
    CHECK(sheets[0]["sprites"][1]["name"].as<std::string>() == "hero-run");
    CHECK(sheets[0]["sprites"][1]["from"]["row"].as<int>() == 13);
    CHECK(sheets[0]["sprites"][1]["to"]["col"].as<int>() == 4);
  }

  TEST_CASE("a scene file without sprite sheets loads with none",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheets_absent");
    save_with_sprite_sheets(save_file.path);
    edit_saved_scene(save_file.path,
                     [](YAML::Node& root) { root.remove("sprite_sheets"); });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    loaded.sprite_sheets() = make_test_sprite_sheets();

    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(loaded.sprite_sheets().empty());
  }

  TEMPLATE_TEST_CASE("a new scene resets the sprite sheets to its own defaults",
                     "[authoring][sprite_sheet]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const SpriteSheetLibrary defaults =
        *scene.world_scene_context().sprite_sheets;

    TempFile save_file("sheets_new_scene");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      root["sprite_sheets"] = YAML::Load(k_test_sheet_yaml);
    });
    REQUIRE(scene.load_from_file(save_file.path, error));

    REQUIRE(scene.save_to_file(save_file.path, error));
    REQUIRE(YAML::LoadFile(save_file.path)["sprite_sheets"].size() == 1);
    REQUIRE(*scene.world_scene_context().sprite_sheets != defaults);

    scene.new_scene();
    CHECK(*scene.world_scene_context().sprite_sheets == defaults);

    REQUIRE(scene.save_to_file(save_file.path, error));

    const YAML::Node saved = YAML::LoadFile(save_file.path);
    REQUIRE(saved["sprite_sheets"]);
    CHECK(saved["sprite_sheets"].size() == defaults.sheets.size());
  }

  TEST_CASE("invalid sprite sheet data fails to load and leaves the scene "
            "untouched",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheets_invalid");

    const auto load_with = [&](auto&& edit, std::string& error) {
      save_with_sprite_sheets(save_file.path);
      edit_saved_scene(save_file.path, [&](YAML::Node& root) { edit(root); });

      GridOptions grid_options{};
      AuthoringTestScene loaded(grid_options);
      loaded.new_scene();
      loaded.on_enter();
      const GameObjectId existing =
          create_authored_object(loaded, "Existing", 0.0f, 0.0f);

      const bool ok = loaded.load_from_file(save_file.path, error);
      if (!ok) {
        CHECK(loaded.get_object_manager().objects().size() == 1);
        CHECK(loaded.get_object_manager().get_by_id(existing) != nullptr);
        CHECK(loaded.sprite_sheets().empty());
      }
      return ok;
    };

    const auto fails_mentioning = [&](auto&& edit, const char* expected) {
      std::string error;
      CHECK_FALSE(load_with(edit, error));
      CHECK(error.find(expected) != std::string::npos);
    };

    fails_mentioning(
        [](YAML::Node& root) { root["sprite_sheets"] = std::string("nope"); },
        "sprite_sheets is not a list");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][1]["name"] = std::string("kenney");
        },
        "used twice");

    fails_mentioning(
        [](YAML::Node& root) { root["sprite_sheets"][0].remove("name"); },
        "sprite_sheets[0].name");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["name"] = std::string("two\nlines");
        },
        "sprite_sheets[0].name");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["name"] =
              std::string(k_max_sheet_name_length + 1, 'a');
        },
        "sprite_sheets[0].name");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["image"] = std::string("../evil.png");
        },
        "sprite_sheets[0].image");

    fails_mentioning(
        [](YAML::Node& root) { root["sprite_sheets"][0].remove("image"); },
        "sprite_sheets[0].image");

    fails_mentioning(
        [](YAML::Node& root) { root["sprite_sheets"][0]["width"] = 0; },
        "sprite_sheets[0].width");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["height"] = k_max_sheet_pixels + 1;
        },
        "sprite_sheets[0].height");

    fails_mentioning(
        [](YAML::Node& root) { root["sprite_sheets"][0]["cells_x"] = 0; },
        "sprite_sheets[0].cells_x");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["gap"] = k_max_sheet_gap + 1;
        },
        "sprite_sheets[0].gap");

    fails_mentioning(
        [](YAML::Node& root) { root["sprite_sheets"][0].remove("gap"); },
        "sprite_sheets[0].gap is missing");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["sprites"] = std::string("nope");
        },
        "sprites is not a list");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["sprites"][1]["name"] =
              std::string("hero-idle");
        },
        "sprites[1].name");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["sprites"][0]["from"]["row"] = 0;
        },
        "from.row");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["sprites"][0]["to"]["col"] =
              k_max_sheet_cells + 1;
        },
        "to.col");

    fails_mentioning(
        [](YAML::Node& root) {
          root["sprite_sheets"][0]["sprites"][0].remove("to");
        },
        "to is missing");
  }

  TEST_CASE("a sheet that cannot be drawn is still a valid scene file",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheets_undrawable");
    save_with_sprite_sheets(save_file.path);
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      root["sprite_sheets"][0]["width"] = 340;
      root["sprite_sheets"][0]["sprites"][0]["from"]["row"] = 99;
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(loaded.sprite_sheets().sheets.size() == 2);
  }

  TEST_CASE("a sprite sheet object saves only its own render block and "
            "round-trips",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheet_object");
    save_with_sprite_sheets(save_file.path);

    const YAML::Node saved = YAML::LoadFile(save_file.path);
    bool found = false;
    for (const YAML::Node object_node : saved["objects"]) {
      const YAML::Node render = object_node["render"];
      CHECK_FALSE(render["sprite"]);
      CHECK_FALSE(render["text"]);

      if (render["type"].as<std::string>() != "sprite_sheet") {
        CHECK_FALSE(render["sprite_sheet"]);
        continue;
      }

      found = true;
      CHECK(render["sprite_sheet"]["sheet"].as<std::string>() == "kenney");
      CHECK(render["sprite_sheet"]["sprite"].as<std::string>() == "hero-run");
      CHECK(render["sprite_sheet"]["frames_per_second"].as<float>() == 12.5f);
      CHECK_FALSE(render["sprite_sheet"]["loop"].as<bool>());
      CHECK(render["sprite_sheet"]["flip_x"].as<bool>());
    }
    CHECK(found);

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject expected = make_test_sprite_sheet_object();
    const GameObject* loaded_object = nullptr;
    for (const GameObject& object : loaded.get_object_manager().objects()) {
      if (object.render.type == RenderType::SpriteSheet) {
        loaded_object = &object;
      }
    }

    check_sprite_sheet_object(loaded_object, expected);
  }

  TEST_CASE("an object that names a missing sheet or sprite still loads",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheet_object_missing");
    save_with_sprite_sheets(save_file.path);
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      for (auto object_node : root["objects"]) {
        if (object_node["render"]["type"].as<std::string>() == "sprite_sheet") {
          object_node["render"]["sprite_sheet"]["sheet"] = std::string("gone");
          object_node["render"]["sprite_sheet"]["sprite"] = std::string();
        }
      }
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject* loaded_object = nullptr;
    for (const GameObject& object : loaded.get_object_manager().objects()) {
      if (object.render.type == RenderType::SpriteSheet) {
        loaded_object = &object;
      }
    }

    REQUIRE(loaded_object != nullptr);
    CHECK(loaded_object->render.sprite_sheet.sheet == "gone");
    CHECK(loaded_object->render.sprite_sheet.sprite.empty());
  }

  TEST_CASE("invalid sprite sheet object data fails to load and leaves the "
            "scene untouched",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheet_object_invalid");

    const auto load_with = [&](auto&& edit, std::string& error) {
      save_with_sprite_sheets(save_file.path);
      edit_saved_scene(save_file.path, [&](YAML::Node& root) {
        for (auto object_node : root["objects"]) {
          if (object_node["render"]["type"].as<std::string>() ==
              "sprite_sheet") {
            edit(object_node["render"]);
          }
        }
      });

      GridOptions grid_options{};
      AuthoringTestScene loaded(grid_options);
      loaded.new_scene();
      loaded.on_enter();
      const GameObjectId existing =
          create_authored_object(loaded, "Existing", 0.0f, 0.0f);

      const bool ok = loaded.load_from_file(save_file.path, error);
      if (!ok) {
        CHECK(loaded.get_object_manager().objects().size() == 1);
        CHECK(loaded.get_object_manager().get_by_id(existing) != nullptr);
      }
      return ok;
    };

    std::string error;

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render.remove("sprite_sheet"); }, error));
    CHECK(error.find("sprite sheet render data") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["sprite_sheet"].remove("sheet"); },
        error));
    CHECK(error.find("sprite_sheet.sheet") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) { render["sprite_sheet"].remove("sprite"); },
        error));
    CHECK(error.find("sprite_sheet.sprite") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) {
          render["sprite_sheet"]["sheet"] = std::string("two\nlines");
        },
        error));
    CHECK(error.find("sprite_sheet.sheet") != std::string::npos);

    CHECK_FALSE(load_with(
        [](YAML::Node render) {
          render["sprite_sheet"]["sprite"] =
              std::string(k_max_sheet_name_length + 1, 'a');
        },
        error));
    CHECK(error.find("sprite_sheet.sprite") != std::string::npos);
  }

  TEMPLATE_TEST_CASE("a sprite sheet object survives play, stop, reset, save "
                     "and load",
                     "[authoring][sprite_sheet]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const GameObject expected = make_test_sprite_sheet_object();
    const GameObjectId id =
        create_authored_sprite_sheet_object(scene, expected);

    scene.play_runtime();
    Input input;
    for (int i = 0; i < 3; ++i) {
      scene.update(1.0f / 60.0f, input);
    }
    scene.stop_runtime();
    check_sprite_sheet_object(scene.get_object_manager().get_by_id(id),
                              expected);

    scene.reset_runtime();
    scene.stop_runtime();
    check_sprite_sheet_object(scene.get_object_manager().get_by_id(id),
                              expected);

    TempFile save_file("sheet_object_scene_types");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    TestType loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));
    check_sprite_sheet_object(loaded.get_object_manager().get_by_id(id),
                              expected);
  }

  namespace {

    [[nodiscard]] const GameObject*
    find_sprite_sheet_object(AuthoringTestScene& scene) {
      for (const GameObject& object : scene.get_object_manager().objects()) {
        if (object.render.type == RenderType::SpriteSheet) {
          return &object;
        }
      }
      return nullptr;
    }

  } // namespace

  TEST_CASE("a sprite sheet object without speed or loop loads with the "
            "defaults",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheet_object_defaults");
    save_with_sprite_sheets(save_file.path);
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      for (auto object_node : root["objects"]) {
        if (object_node["render"]["type"].as<std::string>() == "sprite_sheet") {
          object_node["render"]["sprite_sheet"].remove("frames_per_second");
          object_node["render"]["sprite_sheet"].remove("loop");
        }
      }
    });

    GridOptions grid_options{};
    AuthoringTestScene loaded(grid_options);
    std::string error;
    REQUIRE(loaded.load_from_file(save_file.path, error));

    const GameObject* object = find_sprite_sheet_object(loaded);
    REQUIRE(object != nullptr);
    CHECK(object->render.sprite_sheet.frames_per_second ==
          k_default_frames_per_second);
    CHECK(object->render.sprite_sheet.loop);
  }

  TEST_CASE("sprite sheet speed is clamped on load and a non-finite speed "
            "is rejected",
            "[authoring][sprite_sheet]") {
    TempFile save_file("sheet_object_speed");

    const auto load_with_speed = [&](const std::string& value,
                                     std::string& error) {
      save_with_sprite_sheets(save_file.path);
      edit_saved_scene(save_file.path, [&](YAML::Node& root) {
        for (auto object_node : root["objects"]) {
          if (object_node["render"]["type"].as<std::string>() ==
              "sprite_sheet") {
            object_node["render"]["sprite_sheet"]["frames_per_second"] = value;
          }
        }
      });

      GridOptions grid_options{};
      AuthoringTestScene loaded(grid_options);
      const bool ok = loaded.load_from_file(save_file.path, error);
      if (!ok) {
        return -1.0f;
      }

      const GameObject* object = find_sprite_sheet_object(loaded);
      REQUIRE(object != nullptr);
      return object->render.sprite_sheet.frames_per_second;
    };

    std::string error;
    CHECK(load_with_speed("1000", error) == k_max_frames_per_second);
    CHECK(load_with_speed("0", error) == k_min_frames_per_second);
    CHECK(load_with_speed("-5", error) == k_min_frames_per_second);
    CHECK(load_with_speed("24", error) == 24.0f);

    CHECK(load_with_speed(".nan", error) == -1.0f);
    CHECK(error.find("frames_per_second") != std::string::npos);
  }

  TEMPLATE_TEST_CASE("a sprite sheet object animates while playing, holds "
                     "when paused and restarts on stop and reset",
                     "[authoring][sprite_sheet][animation]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    SpriteSheet sheet;
    sheet.name = "sheet";
    sheet.image = "sheet.png";
    sheet.width = 64;
    sheet.height = 16;
    sheet.cells_x = 4;
    sheet.cells_y = 1;
    sheet.gap = 0;
    sheet.sprites.push_back(SheetSprite{"run", 1, 1, 1, 4});
    scene.world_scene_context().sprite_sheets->sheets.push_back(sheet);

    GameObject object = make_test_object("Runner", 500.0f, 20.0f);
    object.render.type = RenderType::SpriteSheet;
    object.render.sprite_sheet.sheet = "sheet";
    object.render.sprite_sheet.sprite = "run";
    object.render.sprite_sheet.frames_per_second = 8.0f;
    object.render.sprite_sheet.loop = true;
    const GameObjectId id = create_authored_sprite_sheet_object(scene, object);

    const auto frame = [&] {
      const GameObject* live = scene.get_object_manager().get_by_id(id);
      REQUIRE(live != nullptr);
      return live->runtime.frame;
    };

    Input input;
    constexpr float k_one_frame = 0.125f;

    REQUIRE(scene.runtime_stopped());
    scene.update(k_one_frame, input);
    CHECK(frame() == 0);

    scene.play_runtime();
    scene.update(k_one_frame, input);
    scene.update(k_one_frame, input);
    scene.update(k_one_frame, input);
    CHECK(frame() == 3);

    scene.update(k_one_frame, input);
    CHECK(frame() == 0);

    scene.update(k_one_frame, input);
    CHECK(frame() == 1);

    scene.pause_runtime();
    scene.update(k_one_frame, input);
    scene.update(k_one_frame, input);
    CHECK(frame() == 1);

    scene.play_runtime();
    scene.update(k_one_frame, input);
    CHECK(frame() == 2);

    scene.stop_runtime();
    CHECK(frame() == 0);

    scene.play_runtime();
    scene.update(k_one_frame, input);
    CHECK(frame() == 1);

    scene.reset_runtime();
    CHECK(frame() == 0);

    scene.update(k_one_frame, input);
    CHECK(frame() == 1);

    const GameObject* live = scene.get_object_manager().get_by_id(id);
    REQUIRE(live != nullptr);
    CHECK(live->render.sprite_sheet.sprite == "run");
    CHECK(live->render.sprite_sheet.frames_per_second == 8.0f);
  }

  namespace {

    [[nodiscard]] SpriteSheetLibrary make_edited_sprite_sheets() {
      SpriteSheetLibrary library = make_test_sprite_sheets();
      library.sheets.front().sprites.push_back(SheetSprite{"jump", 2, 1, 2, 2});
      library.sheets.front().gap = 0;
      return library;
    }

  } // namespace

  TEMPLATE_TEST_CASE("a sprite sheets change marks dirty and undoes, redoes, "
                     "saves and loads",
                     "[authoring][sprite_sheet][undo]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const WorldSceneContext context = scene.world_scene_context();
    REQUIRE(context.sprite_sheets != nullptr);

    TempFile setup_save("sprite_sheets_change_setup");
    std::string error;
    REQUIRE(scene.save_to_file(setup_save.path, error));
    CHECK_FALSE(scene.is_dirty());

    const SpriteSheetLibrary before = *context.sprite_sheets;
    *context.sprite_sheets = make_edited_sprite_sheets();
    scene.record_editor_command(make_sprite_sheets_change(
        "Add sprite sheet", before, *context.sprite_sheets));

    CHECK(scene.is_dirty());
    CHECK(*context.sprite_sheets == make_edited_sprite_sheets());

    REQUIRE(scene.undo_editor_command());
    CHECK(*context.sprite_sheets == before);

    REQUIRE(scene.redo_editor_command());
    CHECK(*context.sprite_sheets == make_edited_sprite_sheets());

    TempFile redo_save("sprite_sheets_change_redo");
    REQUIRE(scene.save_to_file(redo_save.path, error));
    CHECK_FALSE(scene.is_dirty());

    TestType loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(redo_save.path, error));
    CHECK(*loaded.world_scene_context().sprite_sheets ==
          make_edited_sprite_sheets());

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.is_dirty());

    TempFile undo_save("sprite_sheets_change_undo");
    REQUIRE(scene.save_to_file(undo_save.path, error));

    TestType loaded_after_undo(800, 600, grid_options);
    REQUIRE(loaded_after_undo.load_from_file(undo_save.path, error));
    CHECK(*loaded_after_undo.world_scene_context().sprite_sheets == before);
  }

  TEMPLATE_TEST_CASE("sprite sheets cannot be undone while the scene is "
                     "playing",
                     "[authoring][sprite_sheet][undo]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const WorldSceneContext context = scene.world_scene_context();
    const SpriteSheetLibrary before = *context.sprite_sheets;
    *context.sprite_sheets = make_edited_sprite_sheets();
    scene.record_editor_command(make_sprite_sheets_change(
        "Add sprite sheet", before, *context.sprite_sheets));

    scene.play_runtime();
    CHECK_FALSE(scene.undo_editor_command());
    CHECK(*context.sprite_sheets == make_edited_sprite_sheets());

    scene.stop_runtime();
    REQUIRE(scene.undo_editor_command());
    CHECK(*context.sprite_sheets == before);
  }

  namespace {

    [[nodiscard]] const GameObject& platformer_player(PlatformerScene& scene) {
      const GameObject* player = scene.get_object_manager().get_by_id(
          scene.platformer_state().player_id);
      REQUIRE(player != nullptr);
      return *player;
    }

  } // namespace

  TEST_CASE("a new platformer scene comes with its sprite sheet and state "
            "sprites",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    CHECK(*scene.world_scene_context().sprite_sheets ==
          platformer_factory::create_default_sprite_sheets());
    CHECK(*scene.world_scene_context().event_bindings ==
          platformer_factory::create_default_event_bindings());

    const GameObject& player = platformer_player(scene);
    REQUIRE(player.render.type == RenderType::SpriteSheet);
    CHECK(resolve_sprite_sheet_frame(*scene.world_scene_context().sprite_sheets,
                                     player.render.sprite_sheet, 0)
              .has_value());
  }

  TEST_CASE("each scene type names its player and defines its states",
            "[authoring][state]") {
    GridOptions grid_options{};

    PlatformerScene platformer(800, 600, grid_options);
    CHECK(platformer.player_concept_id() == platformer_ids::player_concept);
    CHECK(platformer.state_descriptors().size() == 4);

    SimpleShooterScene shooter(800, 600, grid_options);
    CHECK(shooter.player_concept_id() == simple_shooter_ids::player_concept);
    CHECK(shooter.state_descriptors().size() == 2);

    ArtilleryScene artillery(800, 600, grid_options);
    CHECK(artillery.player_concept_id() == artillery_ids::tank_concept);
    CHECK(artillery.state_descriptors().size() == 3);

    for (const Scene* scene : {static_cast<const Scene*>(&platformer),
                               static_cast<const Scene*>(&shooter),
                               static_cast<const Scene*>(&artillery)}) {
      for (const StateDescriptor& descriptor : scene->state_descriptors()) {
        CHECK(descriptor.owner == scene->player_concept_id());
      }
    }
  }

  TEST_CASE("every scene type seeds its bindings", "[authoring][state]") {
    GridOptions grid_options{};

    PlatformerScene platformer(800, 600, grid_options);
    platformer.new_scene();
    CHECK_FALSE(platformer.world_scene_context().event_bindings->empty());

    SimpleShooterScene shooter(800, 600, grid_options);
    shooter.new_scene();
    CHECK_FALSE(shooter.world_scene_context().event_bindings->empty());

    ArtilleryScene artillery(800, 600, grid_options);
    artillery.new_scene();
    CHECK_FALSE(artillery.world_scene_context().event_bindings->empty());
  }

  TEST_CASE("platformer state bindings save and load with the scene",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    EventBindingLibrary& bindings = *scene.world_scene_context().event_bindings;
    bindings.find_state(platformer_states::running)->sprite.sprite =
        "creature-idle";
    bindings.find_state(platformer_states::running)->sprite.frames_per_second =
        20.0f;
    bindings.find_state(platformer_states::running)->sprite.loop = false;
    bindings.find_state(platformer_states::jumping)->sprite = {};

    TempFile save_file("platformer_state_round_trip");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));

    const YAML::Node saved = YAML::LoadFile(save_file.path);
    REQUIRE(saved["events"]["states"].IsSequence());
    CHECK(saved["events"]["states"].size() == 4);
    CHECK_FALSE(saved["platformer"]["animations"]);

    PlatformerScene loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));

    CHECK(*loaded.world_scene_context().event_bindings == bindings);
    CHECK(*loaded.world_scene_context().sprite_sheets ==
          *scene.world_scene_context().sprite_sheets);
  }

  TEST_CASE("a platformer file without an events section loads with no "
            "bindings and plays the player's own look",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    TempFile save_file("platformer_state_legacy");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      root.remove("events");
      root.remove("sprite_sheets");
    });

    PlatformerScene loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(loaded.world_scene_context().event_bindings->empty());
    CHECK(loaded.world_scene_context().sprite_sheets->empty());

    Input input;
    loaded.play_runtime();
    for (int i = 0; i < 90; ++i) {
      loaded.update(1.0f / 60.0f, input);
    }

    CHECK_FALSE(
        platformer_player(loaded).runtime.sprite_sheet_override.has_value());
    CHECK_FALSE(platformer_player(loaded).runtime.state.empty());
  }

  TEST_CASE("a platformer file keeps loading when the events section names "
            "states it does not define",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    TempFile save_file("platformer_state_unknown");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      YAML::Node extra;
      extra["id"] = "platformer.player.movement.swimming";
      extra["sheet"] = "kenney";
      extra["sprite"] = "creature-run";
      root["events"]["states"].push_back(extra);
    });

    PlatformerScene loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(loaded.world_scene_context().event_bindings->states.size() == 5);

    Input input;
    loaded.play_runtime();
    for (int i = 0; i < 90; ++i) {
      loaded.update(1.0f / 60.0f, input);
    }

    CHECK(platformer_player(loaded).runtime.state == platformer_states::idle);
  }

  TEST_CASE("a platformer scene plays its state sprites and restores the "
            "authored look and state on stop",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const RenderData authored = platformer_player(scene).render;

    Input input;
    constexpr float k_tick = 1.0f / 60.0f;

    scene.play_runtime();
    scene.update(k_tick, input);
    CHECK(platformer_player(scene).runtime.state == platformer_states::falling);
    REQUIRE(platformer_player(scene).runtime.sprite_sheet_override.has_value());
    CHECK(platformer_player(scene).runtime.sprite_sheet_override->sprite ==
          "creature-fall");

    for (int i = 0; i < 180; ++i) {
      scene.update(k_tick, input);
    }

    REQUIRE(scene.platformer_state().runtime.player_grounded);
    CHECK(platformer_player(scene).runtime.state == platformer_states::idle);
    REQUIRE(platformer_player(scene).runtime.sprite_sheet_override.has_value());
    CHECK(platformer_player(scene).runtime.sprite_sheet_override->sprite ==
          "creature-idle");

    scene.stop_runtime();

    const GameObject& stopped = platformer_player(scene);
    CHECK(stopped.runtime.state.empty());
    CHECK_FALSE(stopped.runtime.sprite_sheet_override.has_value());
    CHECK_FALSE(stopped.runtime.flip_x);
    CHECK(stopped.runtime.frame == 0);
    CHECK(stopped.render.sprite_sheet == authored.sprite_sheet);
  }

  TEST_CASE("reset starts the player's state again from nothing",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    Input input;
    scene.play_runtime();
    scene.update(1.0f / 60.0f, input);
    REQUIRE_FALSE(platformer_player(scene).runtime.state.empty());

    scene.reset_runtime();
    CHECK(platformer_player(scene).runtime.state.empty());
    CHECK_FALSE(
        platformer_player(scene).runtime.sprite_sheet_override.has_value());

    scene.update(1.0f / 60.0f, input);
    CHECK(platformer_player(scene).runtime.state == platformer_states::falling);
  }

  TEST_CASE("pausing holds the player's state and sprite",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    Input input;
    scene.play_runtime();
    scene.update(1.0f / 60.0f, input);
    const std::string state = platformer_player(scene).runtime.state;
    const std::optional<SpriteSheetVisual> shown =
        platformer_player(scene).runtime.sprite_sheet_override;

    scene.pause_runtime();
    for (int i = 0; i < 30; ++i) {
      scene.update(1.0f / 60.0f, input);
    }

    CHECK(platformer_player(scene).runtime.state == state);
    CHECK(platformer_player(scene).runtime.sprite_sheet_override == shown);
  }

  TEST_CASE("editing a state's sprite changes what the player plays",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    EventBindingLibrary& bindings = *scene.world_scene_context().event_bindings;
    const EventBindingLibrary before = bindings;
    bindings.find_state(platformer_states::falling)->sprite.sprite =
        "creature-idle";
    scene.record_editor_command(
        make_event_bindings_change("Change player sprite", before, bindings));

    Input input;
    scene.play_runtime();
    scene.update(1.0f / 60.0f, input);

    REQUIRE(platformer_player(scene).runtime.sprite_sheet_override.has_value());
    CHECK(platformer_player(scene).runtime.sprite_sheet_override->sprite ==
          "creature-idle");
  }

  TEST_CASE("the platformer counts its states as users of a sheet",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    using Names = std::vector<std::string>;

    CHECK(scene.sprite_sheet_users("kenney", {}) ==
          Names{"Platformer Player", "the Player Idle state",
                "the Player Running state", "the Player Jumping state",
                "the Player Falling state"});
    CHECK(scene.sprite_sheet_users("kenney", "creature-run") ==
          Names{"the Player Running state"});
    CHECK(scene.sprite_sheet_users("kenney", "creature-idle") ==
          Names{"Platformer Player", "the Player Idle state"});
    CHECK(scene.sprite_sheet_users("kenney", "creature-other").empty());
    CHECK(scene.sprite_sheet_users("elsewhere", {}).empty());

    scene.world_scene_context()
        .event_bindings->find_state(platformer_states::running)
        ->sprite = {};
    CHECK(scene.sprite_sheet_users("kenney", "creature-run").empty());
  }

  TEST_CASE("a state the scene does not define still counts as a user of a "
            "sheet, under its id",
            "[authoring][platformer][state]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    StateBinding* extra =
        scene.world_scene_context().event_bindings->find_or_add_state(
            "elsewhere.x");
    REQUIRE(extra != nullptr);
    extra->sprite.sheet = "kenney";
    extra->sprite.sprite = "creature-fall";

    using Names = std::vector<std::string>;
    CHECK(scene.sprite_sheet_users("kenney", "creature-fall") ==
          Names{"the Player Falling state", "the Player elsewhere.x state"});
  }

  TEST_CASE("play animation reactions count as users of a sheet",
            "[authoring][platformer][state][oneshot]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    EventBindingLibrary& bindings = *scene.world_scene_context().event_bindings;
    const PlayAnimation animation{"extra", "boom", 8.0f};

    bindings.find_state(platformer_states::running)->stop.push_back(animation);

    StateBinding* jumping = bindings.find_state(platformer_states::jumping);
    jumping->start.push_back(animation);
    jumping->start.push_back(animation);

    EventBinding* hit =
        bindings.find_or_add_event(platformer_events::player_hit);
    REQUIRE(hit != nullptr);
    hit->reactions.push_back(animation);

    EventBinding* gone = bindings.find_or_add_event("elsewhere.gone");
    REQUIRE(gone != nullptr);
    gone->reactions.push_back(animation);

    using Names = std::vector<std::string>;
    const Names expected{"Player Running:Stop", "Player Jumping:Start",
                         "Player:Hit", "elsewhere.gone"};

    CHECK(scene.sprite_sheet_users("extra", {}) == expected);
    CHECK(scene.sprite_sheet_users("extra", "boom") == expected);
    CHECK(scene.sprite_sheet_users("extra", "other").empty());
    CHECK(scene.sprite_sheet_users("elsewhere", {}).empty());
  }

  TEST_CASE("the state sprite is back on the tick a one-shot ends",
            "[authoring][platformer][state][oneshot]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.play_runtime();

    Input input;
    const auto tick = [&] { scene.update(1.0f / 60.0f, input); };

    for (int i = 0; i < 120; ++i) {
      tick();
    }

    REQUIRE(platformer_player(scene).runtime.sprite_sheet_override.has_value());
    GameObject* player = scene.get_object_manager().get_by_id(
        scene.platformer_state().player_id);
    REQUIRE(player != nullptr);
    REQUIRE(start_one_shot(
        *player, PlayAnimation{"kenney", "creature-run", 12.0f}, false));

    for (int i = 0; i < 600 && platformer_player(scene).runtime.one_shot; ++i) {
      tick();
    }

    REQUIRE_FALSE(platformer_player(scene).runtime.one_shot.has_value());
    REQUIRE(platformer_player(scene).runtime.sprite_sheet_override.has_value());
    CHECK(platformer_player(scene).runtime.sprite_sheet_override->sprite ==
          "creature-idle");
  }

  TEMPLATE_TEST_CASE("an event bindings change marks dirty and undoes, redoes, "
                     "saves and loads",
                     "[authoring][events][undo]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const WorldSceneContext context = scene.world_scene_context();
    REQUIRE(context.event_bindings != nullptr);

    TempFile setup_save("event_bindings_change_setup");
    std::string error;
    REQUIRE(scene.save_to_file(setup_save.path, error));
    CHECK_FALSE(scene.is_dirty());

    const EventBindingLibrary before = *context.event_bindings;
    StateBinding* added = context.event_bindings->find_or_add_state("test.x");
    REQUIRE(added != nullptr);
    added->sprite.sheet = "kenney";
    added->sprite.sprite = "hero-run";
    added->sprite.loop = false;
    EventBinding* started =
        context.event_bindings->find_or_add_event(scene_events::started);
    REQUIRE(started != nullptr);
    started->reactions.push_back(FadeBackground{0.0f, 1.0f, 3.0f});
    const EventBindingLibrary edited = *context.event_bindings;

    scene.record_editor_command(
        make_event_bindings_change("Change player sprite", before, edited));

    CHECK(scene.is_dirty());
    REQUIRE(*context.event_bindings == edited);

    REQUIRE(scene.undo_editor_command());
    CHECK(*context.event_bindings == before);

    REQUIRE(scene.redo_editor_command());
    CHECK(*context.event_bindings == edited);

    TempFile redo_save("event_bindings_change_redo");
    REQUIRE(scene.save_to_file(redo_save.path, error));
    CHECK_FALSE(scene.is_dirty());

    TestType loaded(800, 600, grid_options);
    REQUIRE(loaded.load_from_file(redo_save.path, error));
    CHECK(*loaded.world_scene_context().event_bindings == edited);

    REQUIRE(scene.undo_editor_command());
    CHECK(scene.is_dirty());

    TempFile undo_save("event_bindings_change_undo");
    REQUIRE(scene.save_to_file(undo_save.path, error));

    TestType loaded_after_undo(800, 600, grid_options);
    REQUIRE(loaded_after_undo.load_from_file(undo_save.path, error));
    CHECK(*loaded_after_undo.world_scene_context().event_bindings == before);
  }

  TEMPLATE_TEST_CASE("event bindings cannot be undone while the scene is "
                     "playing",
                     "[authoring][events][undo]", PlatformerScene,
                     ArtilleryScene, SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const WorldSceneContext context = scene.world_scene_context();
    const EventBindingLibrary before = *context.event_bindings;
    StateBinding* added = context.event_bindings->find_or_add_state("test.x");
    REQUIRE(added != nullptr);
    EventBinding* started =
        context.event_bindings->find_or_add_event(scene_events::started);
    REQUIRE(started != nullptr);
    started->reactions.push_back(FadeBackground{0.0f, 1.0f, 3.0f});
    const EventBindingLibrary edited = *context.event_bindings;
    scene.record_editor_command(
        make_event_bindings_change("Change player sprite", before, edited));

    scene.play_runtime();
    CHECK_FALSE(scene.undo_editor_command());
    CHECK(*context.event_bindings == edited);

    scene.stop_runtime();
    REQUIRE(scene.undo_editor_command());
    CHECK(*context.event_bindings == before);
  }

  TEMPLATE_TEST_CASE("a new scene resets the event bindings to its own "
                     "defaults",
                     "[authoring][events]", PlatformerScene, ArtilleryScene,
                     SimpleShooterScene) {
    GridOptions grid_options{};
    TestType scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    const EventBindingLibrary defaults =
        *scene.world_scene_context().event_bindings;

    TempFile save_file("event_bindings_new_scene");
    std::string error;
    REQUIRE(scene.save_to_file(save_file.path, error));
    edit_saved_scene(save_file.path, [](YAML::Node& root) {
      root["events"] = YAML::Load("{states: [{id: test.x}]}");
    });
    REQUIRE(scene.load_from_file(save_file.path, error));

    REQUIRE(scene.world_scene_context().event_bindings->states.size() == 1);
    REQUIRE(*scene.world_scene_context().event_bindings != defaults);

    scene.new_scene();
    CHECK(*scene.world_scene_context().event_bindings == defaults);
  }

  TEST_CASE("invalid event binding data fails to load and leaves the scene "
            "untouched",
            "[authoring][events]") {
    TempFile save_file("event_bindings_invalid");

    const auto fails_mentioning = [&](auto&& edit, const char* expected) {
      GridOptions grid_options{};
      AuthoringTestScene saver(grid_options);
      saver.new_scene();
      saver.on_enter();
      [[maybe_unused]] const GameObjectId box =
          create_authored_object(saver, "Box", 0.0f, 0.0f);
      saver.event_bindings().states.push_back(StateBinding{"test.x", {}});

      std::string error;
      REQUIRE(saver.save_to_file(save_file.path, error));
      edit_saved_scene(save_file.path, [&](YAML::Node& root) { edit(root); });

      AuthoringTestScene loaded(grid_options);
      loaded.new_scene();
      loaded.on_enter();
      const GameObjectId existing =
          create_authored_object(loaded, "Existing", 0.0f, 0.0f);
      loaded.event_bindings().states.push_back(StateBinding{"test.kept", {}});

      CHECK_FALSE(loaded.load_from_file(save_file.path, error));
      CHECK(error.find(expected) != std::string::npos);
      CHECK(loaded.get_object_manager().get_by_id(existing) != nullptr);
      CHECK(loaded.event_bindings().states.size() == 1);
      CHECK(loaded.event_bindings().find_state("test.kept") != nullptr);
    };

    fails_mentioning(
        [](YAML::Node& root) { root["events"] = std::string("nope"); },
        "events is not a map");

    fails_mentioning(
        [](YAML::Node& root) { root["events"]["states"][0].remove("id"); },
        "events.states[0].id is missing");
  }

  TEST_CASE("a file without an events section loads with no bindings",
            "[authoring][events]") {
    GridOptions grid_options{};
    AuthoringTestScene saver(grid_options);
    saver.new_scene();
    saver.on_enter();
    [[maybe_unused]] const GameObjectId box =
        create_authored_object(saver, "Box", 0.0f, 0.0f);
    saver.event_bindings().states.push_back(StateBinding{"test.x", {}});

    TempFile save_file("event_bindings_absent");
    std::string error;
    REQUIRE(saver.save_to_file(save_file.path, error));
    edit_saved_scene(save_file.path,
                     [](YAML::Node& root) { root.remove("events"); });

    AuthoringTestScene loaded(grid_options);
    loaded.event_bindings().states.push_back(StateBinding{"test.kept", {}});
    REQUIRE(loaded.load_from_file(save_file.path, error));
    CHECK(loaded.event_bindings().empty());
  }

  TEST_CASE("other scenes count only objects as users of a sheet",
            "[authoring][sprite_sheet]") {
    GridOptions grid_options{};
    ArtilleryScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();

    *scene.world_scene_context().sprite_sheets = make_test_sprite_sheets();

    GameObject object = make_test_object("Sheet Box", 24.0f, 48.0f);
    object.render.type = RenderType::SpriteSheet;
    object.render.sprite_sheet.sheet = "kenney";
    object.render.sprite_sheet.sprite = "hero-run";
    [[maybe_unused]] const GameObjectId id =
        create_authored_sprite_sheet_object(scene, object);

    using Names = std::vector<std::string>;
    CHECK(scene.sprite_sheet_users("kenney", {}) == Names{"Sheet Box"});
    CHECK(scene.sprite_sheet_users("kenney", "hero-run") == Names{"Sheet Box"});
    CHECK(scene.sprite_sheet_users("kenney", "other").empty());
  }

  namespace {

    [[nodiscard]] std::vector<std::string> tick(AuthoringTestScene& scene,
                                                float dt = 0.1f) {
      const Input input;
      scene.update(dt, input);

      std::vector<std::string> emitted;
      for (const SceneEvent& event : scene.pending_scene_events()) {
        emitted.push_back(event.id);
      }

      scene.clear_scene_events();
      return emitted;
    }

    void bind_fade(AuthoringTestScene& scene, std::string_view event_id,
                   const FadeBackground& fade) {
      EventBinding* binding =
          scene.event_bindings().find_or_add_event(event_id);
      REQUIRE(binding != nullptr);
      binding->reactions.push_back(fade);
    }

    using Ids = std::vector<std::string>;

  } // namespace

  TEST_CASE("scene.started is emitted once when play begins from Stopped",
            "[authoring][events][start]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    CHECK(tick(scene).empty());
    CHECK_FALSE(scene.scene_start_pending());

    scene.play_runtime();
    CHECK(scene.scene_start_pending());

    CHECK(tick(scene) == Ids{"scene.started"});
    CHECK_FALSE(scene.scene_start_pending());
    CHECK(tick(scene).empty());
    CHECK(tick(scene).empty());
  }

  TEST_CASE("scene.started is emitted again on Reset",
            "[authoring][events][start]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.play_runtime();
    REQUIRE(tick(scene) == Ids{"scene.started"});
    REQUIRE(tick(scene).empty());

    scene.reset_runtime();
    CHECK(scene.scene_start_pending());
    CHECK(tick(scene) == Ids{"scene.started"});
    CHECK(tick(scene).empty());
  }

  TEST_CASE("scene.started is not emitted when a paused scene resumes",
            "[authoring][events][start]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.play_runtime();
    REQUIRE(tick(scene) == Ids{"scene.started"});

    scene.pause_runtime();
    CHECK(tick(scene).empty());

    scene.play_runtime();
    CHECK_FALSE(scene.scene_start_pending());
    CHECK(tick(scene).empty());
  }

  TEST_CASE("scene.started waits for a scene paused before its first tick",
            "[authoring][events][start]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.play_runtime();
    scene.pause_runtime();
    CHECK_FALSE(scene.scene_start_pending());
    CHECK(tick(scene).empty());

    scene.play_runtime();
    CHECK(scene.scene_start_pending());
    CHECK(tick(scene) == Ids{"scene.started"});
  }

  TEST_CASE("Stop takes back a start that has not happened yet",
            "[authoring][events][start]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.play_runtime();
    REQUIRE(scene.scene_start_pending());

    scene.stop_runtime();
    CHECK_FALSE(scene.scene_start_pending());
    CHECK(tick(scene).empty());

    scene.play_runtime();
    CHECK(tick(scene) == Ids{"scene.started"});
  }

  TEST_CASE("a bound Scene:Start fades the background in as play begins",
            "[authoring][events][fade]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_fade(scene, scene_events::started, FadeBackground{0.0f, 1.0f, 2.0f});

    CHECK(scene.effects().background_alpha == 1.0f);

    scene.play_runtime();
    CHECK(scene.effects().background_alpha == 1.0f);

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().background_alpha == 0.0f);
    REQUIRE(scene.effects().background_fade.has_value());

    static_cast<void>(tick(scene, 1.0f));
    CHECK(scene.effects().background_alpha == Approx(0.5f));

    static_cast<void>(tick(scene, 1.0f));
    CHECK(scene.effects().background_alpha == 1.0f);
    CHECK_FALSE(scene.effects().background_fade.has_value());
  }

  TEST_CASE("Pause holds a fade, Reset runs it again and Stop restores the "
            "background",
            "[authoring][events][fade]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_fade(scene, scene_events::started, FadeBackground{0.0f, 1.0f, 2.0f});

    scene.play_runtime();
    static_cast<void>(tick(scene));
    static_cast<void>(tick(scene, 1.0f));
    REQUIRE(scene.effects().background_alpha == Approx(0.5f));

    scene.pause_runtime();
    static_cast<void>(tick(scene, 1.0f));
    CHECK(scene.effects().background_alpha == Approx(0.5f));

    scene.play_runtime();
    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().background_alpha == Approx(0.75f));

    scene.reset_runtime();
    CHECK(scene.effects().background_alpha == 1.0f);
    static_cast<void>(tick(scene));
    CHECK(scene.effects().background_alpha == 0.0f);

    scene.stop_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("an event with nothing bound changes nothing",
            "[authoring][events][fade]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_fade(scene, "test.other", FadeBackground{0.0f, 1.0f, 2.0f});

    scene.play_runtime();
    CHECK(tick(scene) == Ids{"scene.started"});
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a paused or stopped scene fires no reactions",
            "[authoring][events][fade]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.emit_on_update("test.thing");
    bind_fade(scene, "test.thing", FadeBackground{0.0f, 1.0f, 2.0f});

    static_cast<void>(tick(scene));
    CHECK(scene.effects() == SceneEffects{});

    scene.play_runtime();
    scene.pause_runtime();
    static_cast<void>(tick(scene));
    CHECK(scene.effects() == SceneEffects{});

    scene.play_runtime();
    static_cast<void>(tick(scene));
    CHECK(scene.effects().background_alpha == 0.0f);
  }

  TEST_CASE("a fade previews while Stopped, clears itself, and Play clears it",
            "[authoring][events][fade][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 1.0f}, "");
    CHECK(scene.effects().background_alpha == 0.0f);

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().background_alpha == Approx(0.5f));
    CHECK(scene.runtime_stopped());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 1.0f}, "");
    REQUIRE(scene.effects().background_alpha == 0.0f);

    scene.play_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("Stop and Reset clear a preview", "[authoring][events][fade]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 5.0f}, "");
    scene.stop_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 5.0f}, "");
    scene.reset_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a reaction cannot be previewed while the scene plays",
            "[authoring][events][fade][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.play_runtime();
    static_cast<void>(tick(scene));

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 1.0f}, "");
    CHECK(scene.effects() == SceneEffects{});

    scene.pause_runtime();
    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 1.0f}, "");
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a flash bound to an event starts when it fires and dims away",
            "[authoring][events][flash]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.emit_on_update("test.thing");

    EventBinding* binding =
        scene.event_bindings().find_or_add_event("test.thing");
    REQUIRE(binding != nullptr);
    binding->reactions.push_back(
        FlashScreen{.strength = 1.0f, .seconds = 0.5f});

    scene.play_runtime();
    static_cast<void>(tick(scene, 0.1f));
    REQUIRE(scene.effects().flash.has_value());
    CHECK_FALSE(scene.effects().flash->preview);
    CHECK(flash_alpha(*scene.effects().flash) == Approx(1.0f));

    scene.emit_on_update("");
    static_cast<void>(tick(scene, 0.1f));
    CHECK(flash_alpha(*scene.effects().flash) == Approx(0.8f));

    scene.pause_runtime();
    static_cast<void>(tick(scene, 0.3f));
    CHECK(flash_alpha(*scene.effects().flash) == Approx(0.8f));

    scene.play_runtime();
    static_cast<void>(tick(scene, 0.5f));
    CHECK_FALSE(scene.effects().flash.has_value());
  }

  TEST_CASE("a flash previews while Stopped, clears itself, and Play clears it",
            "[authoring][events][flash][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    REQUIRE_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(FlashScreen{.seconds = 1.0f}, "");
    REQUIRE(scene.effects().flash.has_value());
    CHECK(scene.effects().flash->preview);
    CHECK(scene.needs_continuous_updates());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().flash.has_value());
    CHECK(scene.runtime_stopped());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects() == SceneEffects{});
    CHECK_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(FlashScreen{.seconds = 1.0f}, "");
    scene.play_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("Stop and Reset clear a flash, and a flash cannot be previewed "
            "while the scene plays",
            "[authoring][events][flash][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(FlashScreen{.seconds = 5.0f}, "");
    scene.stop_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(FlashScreen{.seconds = 5.0f}, "");
    scene.reset_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(FlashScreen{.seconds = 5.0f}, "");
    CHECK(scene.effects() == SceneEffects{});

    scene.pause_runtime();
    scene.preview_reaction(FlashScreen{.seconds = 5.0f}, "");
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a screen fade bound to an event holds its opacity until Stop",
            "[authoring][events][screenfade]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.emit_on_update("test.thing");

    EventBinding* binding =
        scene.event_bindings().find_or_add_event("test.thing");
    REQUIRE(binding != nullptr);
    binding->reactions.push_back(FadeScreen{.seconds = 1.0f});

    scene.play_runtime();
    static_cast<void>(tick(scene, 0.25f));
    REQUIRE(scene.effects().screen_fade.has_value());
    CHECK_FALSE(scene.effects().screen_fade->fade.preview);
    CHECK(fade_alpha(scene.effects().screen_fade->fade) == Approx(0.0f));

    scene.emit_on_update("");
    static_cast<void>(tick(scene, 0.5f));
    CHECK(fade_alpha(scene.effects().screen_fade->fade) == Approx(0.5f));

    scene.pause_runtime();
    static_cast<void>(tick(scene, 5.0f));
    CHECK(fade_alpha(scene.effects().screen_fade->fade) == Approx(0.5f));

    scene.play_runtime();
    static_cast<void>(tick(scene, 5.0f));
    REQUIRE(scene.effects().screen_fade.has_value());
    CHECK(fade_alpha(scene.effects().screen_fade->fade) == 1.0f);

    scene.stop_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a screen fade previews while Stopped, clears itself, and Play "
            "clears it",
            "[authoring][events][screenfade][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    REQUIRE_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(FadeScreen{.seconds = 1.0f}, "");
    REQUIRE(scene.effects().screen_fade.has_value());
    CHECK(scene.effects().screen_fade->fade.preview);
    CHECK(scene.needs_continuous_updates());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().screen_fade.has_value());
    CHECK(scene.runtime_stopped());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects() == SceneEffects{});
    CHECK_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(FadeScreen{.seconds = 1.0f}, "");
    scene.play_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("Stop and Reset clear a screen fade, and one cannot be previewed "
            "while the scene plays",
            "[authoring][events][screenfade][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(FadeScreen{.seconds = 5.0f}, "");
    scene.stop_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(FadeScreen{.seconds = 5.0f}, "");
    scene.reset_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(FadeScreen{.seconds = 5.0f}, "");
    CHECK(scene.effects() == SceneEffects{});

    scene.pause_runtime();
    scene.preview_reaction(FadeScreen{.seconds = 5.0f}, "");
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a shake bound to an event starts when it fires and runs out",
            "[authoring][events][shake]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.emit_on_update("test.thing");

    EventBinding* binding =
        scene.event_bindings().find_or_add_event("test.thing");
    REQUIRE(binding != nullptr);
    binding->reactions.push_back(
        ShakeScreen{.strength = 10.0f, .seconds = 1.0f});

    scene.play_runtime();
    static_cast<void>(tick(scene, 0.1f));
    REQUIRE(scene.effects().shake.has_value());
    CHECK_FALSE(scene.effects().shake->preview);
    CHECK(scene.effects().shake->elapsed == 0.0f);

    scene.emit_on_update("");
    static_cast<void>(tick(scene, 0.25f));
    CHECK(scene.effects().shake->elapsed == Approx(0.25f));

    scene.pause_runtime();
    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().shake->elapsed == Approx(0.25f));

    scene.play_runtime();
    static_cast<void>(tick(scene, 1.0f));
    CHECK_FALSE(scene.effects().shake.has_value());
  }

  TEST_CASE("a shake previews while Stopped, clears itself, and Play clears it",
            "[authoring][events][shake][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    REQUIRE_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(ShakeScreen{.seconds = 1.0f}, "");
    REQUIRE(scene.effects().shake.has_value());
    CHECK(scene.effects().shake->preview);
    CHECK(scene.needs_continuous_updates());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects().shake.has_value());
    CHECK(scene.runtime_stopped());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.effects() == SceneEffects{});
    CHECK_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(ShakeScreen{.seconds = 1.0f}, "");
    scene.play_runtime();
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("Stop and Reset clear a shake, and one cannot be previewed while "
            "the scene plays",
            "[authoring][events][shake][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(ShakeScreen{.seconds = 5.0f}, "");
    scene.stop_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(ShakeScreen{.seconds = 5.0f}, "");
    scene.reset_runtime();
    CHECK(scene.effects() == SceneEffects{});

    scene.preview_reaction(ShakeScreen{.seconds = 5.0f}, "");
    CHECK(scene.effects() == SceneEffects{});

    scene.pause_runtime();
    scene.preview_reaction(ShakeScreen{.seconds = 5.0f}, "");
    CHECK(scene.effects() == SceneEffects{});
  }

  TEST_CASE("a preview does not hold up the scene's own start",
            "[authoring][events][fade][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_fade(scene, scene_events::started, FadeBackground{0.5f, 1.0f, 2.0f});

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 5.0f}, "");
    scene.play_runtime();

    CHECK(tick(scene) == Ids{"scene.started"});
    CHECK(scene.effects().background_alpha == 0.5f);
    CHECK_FALSE(scene.effects().background_fade->preview);
  }

  TEST_CASE("the events a scene describes are logged for the Events tab",
            "[authoring][events][recent]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.emit_on_update("test.undescribed");

    const RecentEvents* recent = scene.world_scene_context().recent_events;
    REQUIRE(recent != nullptr);
    CHECK(recent->entries.empty());

    scene.play_runtime();
    static_cast<void>(tick(scene));
    static_cast<void>(tick(scene));

    REQUIRE(recent->entries.size() == 1);
    CHECK(recent->entries[0].id == "scene.started");
    CHECK(recent->fired_within("scene.started", 0.5f));

    scene.stop_runtime();
    CHECK(recent->entries.empty());
    CHECK(recent->elapsed == 0.0f);
  }

  TEST_CASE("every scene type lists the events it defines",
            "[authoring][events]") {
    GridOptions grid_options{};

    PlatformerScene platformer(800, 600, grid_options);
    SimpleShooterScene shooter(800, 600, grid_options);
    ArtilleryScene artillery(800, 600, grid_options);

    REQUIRE(platformer.event_descriptors().size() == 1);
    CHECK(platformer.event_descriptors()[0].id == "platformer.player.hit");
    CHECK(platformer.event_descriptors()[0].label == "Player:Hit");
    CHECK(platformer.event_descriptors()[0].owner ==
          platformer.player_concept_id());

    REQUIRE(shooter.event_descriptors().size() == 2);
    CHECK(shooter.event_descriptors()[0].id == "simple_shooter.player.fired");
    CHECK(shooter.event_descriptors()[0].label == "Player:Fired");
    CHECK(shooter.event_descriptors()[0].owner == shooter.player_concept_id());
    CHECK(shooter.event_descriptors()[1].id ==
          "simple_shooter.enemy.destroyed");
    CHECK(shooter.event_descriptors()[1].label == "Enemy:Destroyed");
    CHECK(shooter.event_descriptors()[1].owner ==
          simple_shooter_ids::enemy_concept);

    REQUIRE(artillery.event_descriptors().size() == 2);
    CHECK(artillery.event_descriptors()[0].id == "artillery.round_reset");
    CHECK(artillery.event_descriptors()[0].label == "Artillery:Round reset");
    CHECK(artillery.event_descriptors()[0].owner == "artillery");
    CHECK(artillery.event_descriptors()[1].id == "artillery.tank.hit");
    CHECK(artillery.event_descriptors()[1].label == "Tank:Hit");
    CHECK(artillery.event_descriptors()[1].owner ==
          artillery.player_concept_id());

    const EventDescriptor* started = scene_event_descriptors::find(
        platformer.event_descriptors(), "scene.started");
    REQUIRE(started != nullptr);
    CHECK(started->label == "Scene:Start");
    CHECK(started->owner == "scene");

    CHECK(scene_event_descriptors::find(artillery.event_descriptors(),
                                        "artillery.round_reset") != nullptr);
    CHECK(scene_event_descriptors::find(platformer.event_descriptors(),
                                        "artillery.round_reset") == nullptr);
    CHECK(scene_event_descriptors::find(platformer.event_descriptors(),
                                        "round_reset") == nullptr);
  }

  TEST_CASE("artillery emits artillery.round_reset when a round resets",
            "[authoring][events][artillery]") {
    GridOptions grid_options{};
    ArtilleryScene scene(800, 600, grid_options);
    scene.new_scene();

    const auto count_resets = [&] {
      return std::ranges::count(scene.pending_scene_events(),
                                std::string_view("artillery.round_reset"),
                                &SceneEvent::id);
    };

    CHECK(count_resets() == 1);

    scene.clear_scene_events();
    CHECK(count_resets() == 0);
  }

  TEST_CASE("a new scene binds the events it has always made a sound for",
            "[authoring][events]") {
    GridOptions grid_options{};

    PlatformerScene platformer(800, 600, grid_options);
    platformer.new_scene();
    const EventBindingLibrary& platformer_bindings =
        *platformer.world_scene_context().event_bindings;
    CHECK(platformer_bindings.events.size() == 1);
    CHECK(platformer_bindings.find_event(platformer_events::player_hit) !=
          nullptr);

    SimpleShooterScene shooter(800, 600, grid_options);
    shooter.new_scene();
    const EventBindingLibrary& shooter_bindings =
        *shooter.world_scene_context().event_bindings;
    CHECK(shooter_bindings.events.size() == 2);
    CHECK(shooter_bindings.find_event(simple_shooter_events::player_fired) !=
          nullptr);
    CHECK(shooter_bindings.find_event(simple_shooter_events::enemy_destroyed) !=
          nullptr);

    ArtilleryScene artillery(800, 600, grid_options);
    artillery.new_scene();
    const EventBindingLibrary& artillery_bindings =
        *artillery.world_scene_context().event_bindings;
    CHECK(artillery_bindings.events.size() == 1);
    CHECK(artillery_bindings.find_event(artillery_events::tank_hit) != nullptr);
  }

  namespace {

    [[nodiscard]] std::vector<std::string>
    tick_sounds(AuthoringTestScene& scene, float dt = 0.1f) {
      const Input input;
      scene.update(dt, input);

      std::vector<std::string> requested(scene.pending_sound_requests().begin(),
                                         scene.pending_sound_requests().end());

      scene.clear_scene_events();
      scene.clear_sound_requests();
      return requested;
    }

    void bind_sound(AuthoringTestScene& scene, SceneEventKind kind,
                    std::string_view id, std::string_view name) {
      std::vector<Reaction>* reactions =
          scene.event_bindings().find_or_add_reactions(kind, id);
      REQUIRE(reactions != nullptr);
      reactions->push_back(PlaySound{std::string(name)});
    }

    [[nodiscard]] SceneViewport keyboard_viewport() {
      SceneViewport viewport{};
      viewport.width = 800;
      viewport.height = 600;
      viewport.keyboard_input_enabled = true;
      return viewport;
    }

    struct PlayedScene {
      Input input;
      std::vector<std::string> heard;

      void press(SDL_Scancode scancode) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.scancode = scancode;
        input.process_event(event);
      }

      void tick(Scene& scene, int count = 1) {
        for (int i = 0; i < count; ++i) {
          scene.update(1.0f / 60.0f, input);
          input.consume_fixed_update_presses();

          for (const std::string& name : scene.pending_sound_requests()) {
            heard.push_back(name);
          }

          scene.clear_scene_events();
          scene.clear_sound_requests();
        }
      }
    };

  } // namespace

  TEST_CASE("a state's start hook asks for its sound while the scene plays",
            "[authoring][events][sound]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_sound(scene, SceneEventKind::StateStart, "test.state", "jump.wav");
    scene.emit_on_update("test.state", SceneEventKind::StateStart);
    scene.play_runtime();

    CHECK(tick_sounds(scene) == Ids{"jump.wav"});
    CHECK(tick_sounds(scene) == Ids{"jump.wav"});
  }

  TEST_CASE("a state's stop hook and start hook ask for their own sounds",
            "[authoring][events][sound]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_sound(scene, SceneEventKind::StateStart, "test.state", "start.wav");
    bind_sound(scene, SceneEventKind::StateStop, "test.state", "stop.wav");
    scene.play_runtime();

    scene.emit_on_update("test.state", SceneEventKind::StateStop);
    CHECK(tick_sounds(scene) == Ids{"stop.wav"});

    scene.emit_on_update("test.state", SceneEventKind::StateStart);
    CHECK(tick_sounds(scene) == Ids{"start.wav"});
  }

  TEST_CASE("an event bound to a sound asks for it",
            "[authoring][events][sound]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_sound(scene, SceneEventKind::Event, scene_events::started,
               "explosion.wav");
    scene.play_runtime();

    CHECK(tick_sounds(scene) == Ids{"explosion.wav"});
    CHECK(tick_sounds(scene).empty());
  }

  TEST_CASE("a hook with nothing bound asks for no sound",
            "[authoring][events][sound]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_sound(scene, SceneEventKind::StateStart, "test.other", "jump.wav");
    scene.emit_on_update("test.state", SceneEventKind::StateStart);
    scene.play_runtime();

    CHECK(tick_sounds(scene).empty());
  }

  TEST_CASE("a paused or stopped scene asks for no sound",
            "[authoring][events][sound]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_sound(scene, SceneEventKind::StateStart, "test.state", "jump.wav");
    scene.emit_on_update("test.state", SceneEventKind::StateStart);

    CHECK(tick_sounds(scene).empty());

    scene.play_runtime();
    CHECK(tick_sounds(scene) == Ids{"jump.wav"});

    scene.pause_runtime();
    CHECK(tick_sounds(scene).empty());

    scene.play_runtime();
    CHECK(tick_sounds(scene) == Ids{"jump.wav"});
  }

  TEST_CASE("Stop and Reset clear the sound requests nobody collected",
            "[authoring][events][sound]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    bind_sound(scene, SceneEventKind::StateStart, "test.state", "jump.wav");
    scene.emit_on_update("test.state", SceneEventKind::StateStart);
    scene.play_runtime();

    const Input input;
    scene.update(0.1f, input);
    REQUIRE(scene.pending_sound_requests().size() == 1);

    scene.stop_runtime();
    CHECK(scene.pending_sound_requests().empty());

    scene.play_runtime();
    scene.update(0.1f, input);
    REQUIRE(scene.pending_sound_requests().size() == 1);

    scene.reset_runtime();
    CHECK(scene.pending_sound_requests().empty());
  }

  TEST_CASE("a sound can be tested while Stopped and not while playing",
            "[authoring][events][sound][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(PlaySound{"jump.wav"}, "");
    REQUIRE(scene.pending_sound_requests().size() == 1);
    CHECK(scene.pending_sound_requests()[0] == "jump.wav");
    CHECK(scene.effects() == SceneEffects{});

    scene.clear_sound_requests();
    scene.play_runtime();
    static_cast<void>(tick_sounds(scene));

    scene.preview_reaction(PlaySound{"jump.wav"}, "");
    CHECK(scene.pending_sound_requests().empty());

    scene.pause_runtime();
    scene.preview_reaction(PlaySound{"jump.wav"}, "");
    CHECK(scene.pending_sound_requests().empty());
  }

  TEST_CASE("a tested sound that was not collected is dropped by Play",
            "[authoring][events][sound][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(PlaySound{"jump.wav"}, "");
    scene.stop_runtime();

    CHECK(scene.pending_sound_requests().empty());
  }

  TEST_CASE("a state the scene does not define is not listed in the latest "
            "events",
            "[authoring][events][recent]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    scene.play_runtime();

    static_cast<void>(tick_sounds(scene));
    REQUIRE(scene.world_scene_context().recent_events->entries.size() == 1);

    scene.emit_on_update(std::string(scene_events::started),
                         SceneEventKind::StateStart);
    static_cast<void>(tick_sounds(scene));
    static_cast<void>(tick_sounds(scene));

    CHECK(scene.world_scene_context().recent_events->entries.size() == 1);
  }

  TEST_CASE("a new platformer scene asks for its jump sound on entering "
            "Jumping, once",
            "[authoring][platformer][events][sound]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    PlayedScene played;
    played.tick(scene, 120);
    CHECK(played.heard.empty());

    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene);
    CHECK(played.heard == Ids{"jump.wav"});

    played.heard.clear();
    played.tick(scene, 120);
    CHECK(played.heard.empty());
  }

  TEST_CASE("the jump sound is gone once the binding is removed",
            "[authoring][platformer][events][sound]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());

    EventBindingLibrary& bindings = *scene.world_scene_context().event_bindings;
    bindings.find_state(platformer_states::jumping)->start.clear();
    scene.play_runtime();

    PlayedScene played;
    played.tick(scene, 120);
    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene, 30);

    CHECK(played.heard.empty());
  }

  TEST_CASE("a new artillery scene asks for its shot sound when a tank fires",
            "[authoring][artillery][events][sound]") {
    GridOptions grid_options{};
    ArtilleryScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    PlayedScene played;
    played.tick(scene, 10);
    CHECK(played.heard.empty());

    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene, 3);
    CHECK(played.heard == Ids{"shoot.wav"});

    played.tick(scene, 20);
    CHECK(played.heard == Ids{"shoot.wav"});
  }

  namespace {

    [[nodiscard]] const RecentEvent*
    find_recent(const Scene& scene, std::string_view id,
                SceneEventKind kind = SceneEventKind::Event) {
      const RecentEvents* recent = scene.world_scene_context().recent_events;

      for (const RecentEvent& entry : recent->entries) {
        if (entry.id == id && entry.kind == kind) {
          return &entry;
        }
      }

      return nullptr;
    }

    [[nodiscard]] GameObject* find_with_concept(Scene& scene,
                                                std::string_view concept_id) {
      for (GameObject& object : scene.get_object_manager().objects()) {
        if (object.semantics.concept_id == concept_id) {
          return &object;
        }
      }

      return nullptr;
    }

  } // namespace

  TEST_CASE("a new platformer scene asks for its hit sound on a hazard",
            "[authoring][platformer][events][sound]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());

    GameObject* player =
        find_with_concept(scene, platformer_ids::player_concept);
    REQUIRE(player != nullptr);
    const std::string player_name = player->identity.name;

    scene.get_object_manager().create_object(platformer_factory::create_hazard(
        player->transform.x, player->transform.y));
    scene.play_runtime();

    PlayedScene played;
    played.tick(scene);
    CHECK(played.heard == Ids{"explosion.wav"});

    const RecentEvent* hit = find_recent(scene, platformer_events::player_hit);
    REQUIRE(hit != nullptr);
    CHECK(hit->subject == player_name);
  }

  TEST_CASE("a new shooter scene asks for its shot sound when the player fires",
            "[authoring][shooter][events][sound]") {
    GridOptions grid_options{};
    SimpleShooterScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    const GameObject* player =
        find_with_concept(scene, simple_shooter_ids::player_concept);
    REQUIRE(player != nullptr);
    const std::string player_name = player->identity.name;

    PlayedScene played;
    played.tick(scene, 10);
    CHECK(played.heard.empty());

    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene);
    CHECK(played.heard == Ids{"shoot.wav"});

    const RecentEvent* fired =
        find_recent(scene, simple_shooter_events::player_fired);
    REQUIRE(fired != nullptr);
    CHECK(fired->subject == player_name);
  }

  TEST_CASE("firing when the object list is full keeps the player as the "
            "event's subject",
            "[authoring][shooter][events]") {
    GridOptions grid_options{};
    SimpleShooterScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    const GameObject* player =
        find_with_concept(scene, simple_shooter_ids::player_concept);
    REQUIRE(player != nullptr);
    const std::string player_name = player->identity.name;

    PlayedScene played;
    played.tick(scene, 10);

    std::vector<GameObject>& objects = scene.get_object_manager().objects();
    objects.shrink_to_fit();
    REQUIRE(objects.size() == objects.capacity());

    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene);

    const RecentEvent* fired =
        find_recent(scene, simple_shooter_events::player_fired);
    REQUIRE(fired != nullptr);
    CHECK(fired->subject == player_name);
  }

  TEST_CASE("a new shooter scene asks for its explosion when an enemy is "
            "destroyed, and the event has no subject",
            "[authoring][shooter][events][sound]") {
    for (const int live_enemies : {1, 2}) {
      GridOptions grid_options{};
      SimpleShooterScene scene(800, 600, grid_options);
      scene.new_scene();
      scene.on_enter();
      scene.set_viewport(keyboard_viewport());
      scene.simple_shooter_state().settings.max_live_enemies = live_enemies;
      scene.play_runtime();

      PlayedScene played;
      played.tick(scene, 2);

      played.press(SDL_SCANCODE_SPACE);
      played.tick(scene);
      REQUIRE(played.heard == Ids{"shoot.wav"});

      GameObject* projectile =
          find_with_concept(scene, simple_shooter_ids::projectile_concept);
      REQUIRE(projectile != nullptr);

      GameObject* enemy = nullptr;
      for (GameObject& object : scene.get_object_manager().objects()) {
        if (simple_shooter_concepts::is_enemy(object)) {
          enemy = &object;
        }
      }
      REQUIRE(enemy != nullptr);

      enemy->transform.x = projectile->transform.x - 6.0f;
      enemy->transform.y = projectile->transform.y - 6.0f;

      played.tick(scene);
      CHECK(played.heard == Ids{"shoot.wav", "explosion.wav"});

      const RecentEvent* destroyed =
          find_recent(scene, simple_shooter_events::enemy_destroyed);
      REQUIRE(destroyed != nullptr);
      CHECK(destroyed->subject.empty());
    }
  }

  TEST_CASE("a new artillery scene asks for its hit sound when a tank is hit",
            "[authoring][artillery][events][sound]") {
    GridOptions grid_options{};
    ArtilleryScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    PlayedScene played;
    played.tick(scene, 10);
    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene, 3);
    REQUIRE(played.heard == Ids{"shoot.wav"});

    const ArtilleryRuntime& runtime = scene.artillery_state().runtime;
    REQUIRE(runtime.projectile_active);

    const GameObjectId target_id =
        runtime.projectile_owner_id == scene.artillery_state().player_one_id
            ? scene.artillery_state().player_two_id
            : scene.artillery_state().player_one_id;

    GameObject* projectile =
        scene.get_object_manager().get_by_id(runtime.projectile_id);
    GameObject* target = scene.get_object_manager().get_by_id(target_id);
    REQUIRE(projectile != nullptr);
    REQUIRE(target != nullptr);

    const std::string target_name = target->identity.name;
    projectile->transform.x = target->transform.x + 4.0f;
    projectile->transform.y = target->transform.y + 4.0f;

    played.tick(scene);
    CHECK(played.heard == Ids{"shoot.wav", "explosion.wav"});

    const RecentEvent* hit = find_recent(scene, artillery_events::tank_hit);
    REQUIRE(hit != nullptr);
    CHECK(hit->subject == target_name);
  }

  TEST_CASE("an animation bound to a tank hit plays on the tank that was hit "
            "and no other",
            "[authoring][artillery][events][oneshot]") {
    GridOptions grid_options{};
    ArtilleryScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());

    const WorldSceneContext context = scene.world_scene_context();
    SpriteSheet sheet;
    sheet.name = "test-sheet";
    sheet.image = "test.png";
    sheet.width = 64;
    sheet.height = 64;
    sheet.cells_x = 4;
    sheet.cells_y = 4;
    sheet.sprites.push_back(SheetSprite{"boom", 1, 1, 1, 4});
    context.sprite_sheets->sheets.push_back(sheet);

    context.event_bindings->find_or_add_event(artillery_events::tank_hit)
        ->reactions.push_back(PlayAnimation{"test-sheet", "boom", 4.0f});

    scene.play_runtime();

    PlayedScene played;
    played.tick(scene, 10);
    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene, 3);

    const ArtilleryRuntime& runtime = scene.artillery_state().runtime;
    REQUIRE(runtime.projectile_active);

    const GameObjectId shooter_id = runtime.projectile_owner_id;
    const GameObjectId target_id =
        shooter_id == scene.artillery_state().player_one_id
            ? scene.artillery_state().player_two_id
            : scene.artillery_state().player_one_id;

    GameObject* projectile =
        scene.get_object_manager().get_by_id(runtime.projectile_id);
    GameObject* target = scene.get_object_manager().get_by_id(target_id);
    REQUIRE(projectile != nullptr);
    REQUIRE(target != nullptr);
    projectile->transform.x = target->transform.x + 4.0f;
    projectile->transform.y = target->transform.y + 4.0f;

    played.tick(scene);

    const GameObject* hit = scene.get_object_manager().get_by_id(target_id);
    const GameObject* shooter =
        scene.get_object_manager().get_by_id(shooter_id);
    REQUIRE(hit != nullptr);
    REQUIRE(shooter != nullptr);

    REQUIRE(hit->runtime.one_shot.has_value());
    CHECK_FALSE(hit->runtime.one_shot->preview);
    REQUIRE(hit->runtime.sprite_sheet_override.has_value());
    CHECK(hit->runtime.sprite_sheet_override->sprite == "boom");
    CHECK_FALSE(shooter->runtime.one_shot.has_value());

    played.tick(scene, 120);
    CHECK_FALSE(scene.get_object_manager()
                    .get_by_id(target_id)
                    ->runtime.one_shot.has_value());
  }

  TEST_CASE("an animation previews on every object of a kind while Stopped "
            "and puts them back",
            "[authoring][events][oneshot][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);

    const auto make = [](std::string concept_id) {
      GameObject object;
      object.semantics.concept_id = std::move(concept_id);
      return object;
    };

    const GameObjectId first =
        scene.get_object_manager().create_object(make("test.player"));
    const GameObjectId second =
        scene.get_object_manager().create_object(make("test.player"));
    const GameObjectId other =
        scene.get_object_manager().create_object(make("test.other"));

    GameObject animated = make("test.other");
    animated.render.type = RenderType::SpriteSheet;
    animated.render.sprite_sheet.sheet = "test-sheet";
    animated.render.sprite_sheet.sprite = "boom";
    animated.render.sprite_sheet.frames_per_second = 4.0f;
    const GameObjectId authored_animation =
        scene.get_object_manager().create_object(animated);

    scene.on_enter();

    SpriteSheet sheet;
    sheet.name = "test-sheet";
    sheet.image = "test.png";
    sheet.width = 64;
    sheet.height = 64;
    sheet.cells_x = 4;
    sheet.cells_y = 4;
    sheet.sprites.push_back(SheetSprite{"boom", 1, 1, 1, 4});
    scene.sprite_sheets().sheets.push_back(sheet);

    REQUIRE_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(PlayAnimation{"test-sheet", "boom", 4.0f},
                           "test.player");

    GameObjectManager& objects = scene.get_object_manager();
    REQUIRE(objects.get_by_id(first)->runtime.one_shot.has_value());
    REQUIRE(objects.get_by_id(second)->runtime.one_shot.has_value());
    CHECK(objects.get_by_id(first)->runtime.one_shot->preview);
    CHECK_FALSE(objects.get_by_id(other)->runtime.one_shot.has_value());
    CHECK(scene.needs_continuous_updates());
    CHECK(scene.runtime_stopped());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(objects.get_by_id(first)->runtime.frame == 2);
    CHECK(objects.get_by_id(second)->runtime.frame == 2);
    CHECK(objects.get_by_id(other)->runtime.frame == 0);
    CHECK(objects.get_by_id(authored_animation)->runtime.frame == 0);

    static_cast<void>(tick(scene, 0.5f));
    CHECK_FALSE(objects.get_by_id(first)->runtime.one_shot.has_value());
    CHECK_FALSE(
        objects.get_by_id(first)->runtime.sprite_sheet_override.has_value());
    CHECK(objects.get_by_id(first)->runtime.frame == 0);
    CHECK_FALSE(scene.needs_continuous_updates());
  }

  TEST_CASE("an animation preview does nothing without a kind to play on, "
            "and Play, Stop and Reset clear it",
            "[authoring][events][oneshot][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);

    GameObject object;
    object.semantics.concept_id = "test.player";
    const GameObjectId id = scene.get_object_manager().create_object(object);

    scene.on_enter();

    SpriteSheet sheet;
    sheet.name = "test-sheet";
    sheet.image = "test.png";
    sheet.width = 64;
    sheet.height = 64;
    sheet.cells_x = 4;
    sheet.cells_y = 4;
    sheet.sprites.push_back(SheetSprite{"boom", 1, 1, 1, 4});
    scene.sprite_sheets().sheets.push_back(sheet);

    const PlayAnimation boom{"test-sheet", "boom", 4.0f};

    scene.preview_reaction(boom, "");
    scene.preview_reaction(boom, "test.nobody");
    CHECK_FALSE(
        scene.get_object_manager().get_by_id(id)->runtime.one_shot.has_value());

    scene.preview_reaction(boom, "test.player");
    REQUIRE(
        scene.get_object_manager().get_by_id(id)->runtime.one_shot.has_value());

    scene.play_runtime();
    CHECK_FALSE(
        scene.get_object_manager().get_by_id(id)->runtime.one_shot.has_value());

    scene.preview_reaction(boom, "test.player");
    CHECK_FALSE(
        scene.get_object_manager().get_by_id(id)->runtime.one_shot.has_value());

    scene.stop_runtime();
    scene.preview_reaction(boom, "test.player");
    scene.reset_runtime();
    scene.stop_runtime();
    CHECK_FALSE(
        scene.get_object_manager().get_by_id(id)->runtime.one_shot.has_value());
  }

  TEST_CASE("a state change is listed in the latest events with its object",
            "[authoring][platformer][events][recent]") {
    GridOptions grid_options{};
    PlatformerScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    const GameObject* player =
        find_with_concept(scene, platformer_ids::player_concept);
    REQUIRE(player != nullptr);
    const std::string player_name = player->identity.name;

    PlayedScene played;
    played.tick(scene, 120);
    CHECK(find_recent(scene, platformer_states::jumping,
                      SceneEventKind::StateStart) == nullptr);

    played.press(SDL_SCANCODE_SPACE);
    played.tick(scene);

    const RecentEvent* start = find_recent(scene, platformer_states::jumping,
                                           SceneEventKind::StateStart);
    REQUIRE(start != nullptr);
    CHECK(start->subject == player_name);

    const RecentEvent* stop =
        find_recent(scene, platformer_states::idle, SceneEventKind::StateStop);
    REQUIRE(stop != nullptr);
    CHECK(stop->subject == player_name);
  }

  TEST_CASE("the shooter asks for no sound from a state hook",
            "[authoring][shooter][events][sound]") {
    GridOptions grid_options{};
    SimpleShooterScene scene(800, 600, grid_options);
    scene.new_scene();
    scene.on_enter();
    scene.set_viewport(keyboard_viewport());
    scene.play_runtime();

    PlayedScene played;
    played.press(SDL_SCANCODE_D);
    played.tick(scene, 30);

    CHECK(played.heard.empty());
  }

  TEST_CASE("the tank is called a tank on the Player tab, everything else a "
            "player",
            "[authoring][state]") {
    GridOptions grid_options{};
    PlatformerScene platformer(800, 600, grid_options);
    SimpleShooterScene shooter(800, 600, grid_options);
    ArtilleryScene artillery(800, 600, grid_options);

    CHECK(platformer.player_concept_label() == "Player");
    CHECK(shooter.player_concept_label() == "Player");
    CHECK(artillery.player_concept_label() == "Tank");
  }

  TEST_CASE("a scene needs continuous updates only while it plays",
            "[authoring][idle]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    CHECK_FALSE(scene.needs_continuous_updates());

    scene.play_runtime();
    CHECK(scene.needs_continuous_updates());

    scene.pause_runtime();
    CHECK_FALSE(scene.needs_continuous_updates());

    scene.play_runtime();
    CHECK(scene.needs_continuous_updates());

    scene.stop_runtime();
    CHECK_FALSE(scene.needs_continuous_updates());

    scene.reset_runtime();
    CHECK(scene.needs_continuous_updates());
  }

  TEST_CASE("a tested fade needs updates until it has finished",
            "[authoring][idle][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();
    REQUIRE_FALSE(scene.needs_continuous_updates());

    scene.preview_reaction(FadeBackground{0.0f, 1.0f, 1.0f}, "");
    CHECK(scene.needs_continuous_updates());

    static_cast<void>(tick(scene, 0.5f));
    CHECK(scene.needs_continuous_updates());

    static_cast<void>(tick(scene, 0.5f));
    CHECK_FALSE(scene.needs_continuous_updates());
  }

  TEST_CASE("a tested sound does not keep the scene updating",
            "[authoring][idle][preview]") {
    GridOptions grid_options{};
    AuthoringTestScene scene(grid_options);
    scene.on_enter();

    scene.preview_reaction(PlaySound{"jump.wav"}, "");

    CHECK_FALSE(scene.needs_continuous_updates());
  }

  TEST_CASE("every real scene type rests while Stopped", "[authoring][idle]") {
    GridOptions grid_options{};

    PlatformerScene platformer(800, 600, grid_options);
    platformer.new_scene();
    platformer.on_enter();
    CHECK_FALSE(platformer.needs_continuous_updates());
    platformer.play_runtime();
    CHECK(platformer.needs_continuous_updates());

    SimpleShooterScene shooter(800, 600, grid_options);
    shooter.new_scene();
    shooter.on_enter();
    CHECK_FALSE(shooter.needs_continuous_updates());
    shooter.play_runtime();
    CHECK(shooter.needs_continuous_updates());

    ArtilleryScene artillery(800, 600, grid_options);
    artillery.new_scene();
    artillery.on_enter();
    CHECK_FALSE(artillery.needs_continuous_updates());
    artillery.play_runtime();
    CHECK(artillery.needs_continuous_updates());
  }

} // namespace prune
