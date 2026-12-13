#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include "prune/core/defaults.hpp"
#include "prune/editor/editor_actions.hpp"
#include "prune/editor/grid_options.hpp"
#include "prune/resources/fonts.hpp"
#include "prune/scene/artillery/artillery_scene.hpp"
#include "prune/scene/object_concept.hpp"
#include "prune/scene/platformer/platformer_scene.hpp"
#include "prune/scene/simple_shooter/simple_shooter_scene.hpp"
#include "prune/scene/text_factory.hpp"
#include "prune/scene/world_scene.hpp"

namespace prune {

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
      [[nodiscard]] std::string_view
      scene_tools_label() const noexcept override {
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

      [[nodiscard]] static YAML::Node settings_snapshot(float value) {
        YAML::Node node;
        node["value"] = value;
        return node;
      }

    protected:
      void update_runtime(WorldState&, float, const Input&, bool) override {}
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
    CHECK(text.runtime.behaviour.empty());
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

} // namespace prune
