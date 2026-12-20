#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include <yaml-cpp/yaml.h>

#include "prune/resources/backgrounds.hpp"
#include "prune/resources/fonts.hpp"
#include "prune/resources/sprite_sheet_images.hpp"
#include "prune/resources/sprites.hpp"
#include "prune/scene/event_bindings_serializer.hpp"
#include "prune/scene/scene_serializer.hpp"

namespace prune {

  namespace {

    struct LoadedSceneState {
      GameObjectManager objects;
      GameObjectId selected_id = k_invalid_game_object_id;
      bool highlight_selected = true;
      SceneBackground background{};
      SpriteSheetLibrary sprite_sheets{};
      EventBindingLibrary event_bindings{};
    };

    const char* to_string(GameObjectType type) noexcept {
      switch (type) {
      case GameObjectType::Runtime:
        return "runtime";
      case GameObjectType::Authored:
      default:
        return "authored";
      }
    }

    bool parse_game_object_type(const YAML::Node& node, GameObjectType& out) {
      if (!node) {
        return false;
      }

      const std::string value = node.as<std::string>();

      if (value == "authored") {
        out = GameObjectType::Authored;
        return true;
      }

      if (value == "runtime") {
        out = GameObjectType::Runtime;
        return true;
      }

      return false;
    }

    const char* to_string(RenderType type) noexcept {
      switch (type) {
      case RenderType::Sprite:
        return "sprite";
      case RenderType::Text:
        return "text";
      case RenderType::SpriteSheet:
        return "sprite_sheet";
      case RenderType::Rectangle:
      default:
        return "rectangle";
      }
    }

    const char* to_string(RenderAnchor anchor) noexcept {
      switch (anchor) {
      case RenderAnchor::Camera:
        return "camera";
      case RenderAnchor::World:
      default:
        return "world";
      }
    }

    bool parse_render_anchor(const YAML::Node& node, RenderAnchor& out) {
      if (!node) {
        out = RenderAnchor::World;
        return true;
      }

      const std::string value = node.as<std::string>();

      if (value == "world") {
        out = RenderAnchor::World;
        return true;
      }

      if (value == "camera") {
        out = RenderAnchor::Camera;
        return true;
      }

      return false;
    }

    bool parse_render_type(const YAML::Node& node, RenderType& out) {
      if (!node) {
        return false;
      }

      const std::string value = node.as<std::string>();

      if (value == "rectangle") {
        out = RenderType::Rectangle;
        return true;
      }

      if (value == "sprite") {
        out = RenderType::Sprite;
        return true;
      }

      if (value == "text") {
        out = RenderType::Text;
        return true;
      }

      if (value == "sprite_sheet") {
        out = RenderType::SpriteSheet;
        return true;
      }

      return false;
    }

    bool read_required_bool(const YAML::Node& node, const char* key,
                            bool& out) {
      if (!node[key]) {
        return false;
      }

      out = node[key].as<bool>();
      return true;
    }

    bool read_required_int(const YAML::Node& node, const char* key, int& out) {
      if (!node[key]) {
        return false;
      }

      out = node[key].as<int>();
      return true;
    }

    bool read_required_uint(const YAML::Node& node, const char* key,
                            GameObjectId& out) {
      if (!node[key]) {
        return false;
      }

      out = node[key].as<GameObjectId>();
      return true;
    }

    bool read_required_float(const YAML::Node& node, const char* key,
                             float& out) {
      if (!node[key]) {
        return false;
      }

      out = node[key].as<float>();
      return true;
    }

    template <typename T>
    void read_optional(const YAML::Node& node, const char* key, T& out) {
      if (node[key]) {
        out = node[key].as<T>();
      }
    }

    bool read_optional_background_float(const YAML::Node& node, const char* key,
                                        float& out, std::string& error) {
      if (!node[key]) {
        return true;
      }

      const float value = node[key].as<float>();

      if (!std::isfinite(value)) {
        error = std::string("background.") + key + " must be a finite number.";
        return false;
      }

      out = value;
      return true;
    }

    YAML::Node make_background_node(const SceneBackground& background) {
      YAML::Node node;
      node["image_key"] = background.image_key;
      node["repeat_x"] = background.repeat_x;
      node["repeat_y"] = background.repeat_y;
      node["scale"] = background.scale;
      node["offset_x"] = background.offset_x;
      node["offset_y"] = background.offset_y;
      node["smooth"] = background.smooth;
      return node;
    }

    bool load_background_from_node(const YAML::Node& root, SceneBackground& out,
                                   std::string& error) {
      out = {};

      const YAML::Node node = root["background"];
      if (!node) {
        return true;
      }

      if (!node.IsMap()) {
        error = "background is not a map.";
        return false;
      }

      read_optional(node, "image_key", out.image_key);

      if (out.has_image() &&
          find_background_resource(out.image_key) == nullptr) {
        error = "background.image_key is not defined: " + out.image_key;
        return false;
      }

      read_optional(node, "repeat_x", out.repeat_x);
      read_optional(node, "repeat_y", out.repeat_y);
      read_optional(node, "smooth", out.smooth);

      if (!read_optional_background_float(node, "scale", out.scale, error) ||
          !read_optional_background_float(node, "offset_x", out.offset_x,
                                          error) ||
          !read_optional_background_float(node, "offset_y", out.offset_y,
                                          error)) {
        return false;
      }

      out.scale =
          std::clamp(out.scale, k_min_background_scale, k_max_background_scale);

      return true;
    }

    YAML::Node make_sprite_sheets_node(const SpriteSheetLibrary& library) {
      YAML::Node sheets(YAML::NodeType::Sequence);

      for (const SpriteSheet& sheet : library.sheets) {
        YAML::Node node;
        node["name"] = sheet.name;
        node["image"] = sheet.image;
        node["width"] = sheet.width;
        node["height"] = sheet.height;
        node["cells_x"] = sheet.cells_x;
        node["cells_y"] = sheet.cells_y;
        node["gap"] = sheet.gap;

        YAML::Node sprites(YAML::NodeType::Sequence);

        for (const SheetSprite& sprite : sheet.sprites) {
          YAML::Node sprite_node;
          sprite_node["name"] = sprite.name;
          sprite_node["from"]["row"] = sprite.start_row;
          sprite_node["from"]["col"] = sprite.start_col;
          sprite_node["to"]["row"] = sprite.end_row;
          sprite_node["to"]["col"] = sprite.end_col;
          sprite_node["from"].SetStyle(YAML::EmitterStyle::Flow);
          sprite_node["to"].SetStyle(YAML::EmitterStyle::Flow);
          sprites.push_back(sprite_node);
        }

        node["sprites"] = sprites;
        sheets.push_back(node);
      }

      return sheets;
    }

    bool read_bounded_int(const YAML::Node& node, const char* key,
                          const std::string& context, int min, int max,
                          int& out, std::string& error) {
      if (!node[key]) {
        error = context + "." + key + " is missing.";
        return false;
      }

      const int value = node[key].as<int>();

      if (value < min || value > max) {
        error = context + "." + key + " must be between " +
                std::to_string(min) + " and " + std::to_string(max) + ".";
        return false;
      }

      out = value;
      return true;
    }

    bool read_sheet_cell(const YAML::Node& sprite, const char* key,
                         const std::string& context, int& row, int& col,
                         std::string& error) {
      const YAML::Node cell = sprite[key];
      const std::string cell_context = context + "." + key;

      if (!cell || !cell.IsMap()) {
        error = cell_context + " is missing.";
        return false;
      }

      return read_bounded_int(cell, "row", cell_context, 1, k_max_sheet_cells,
                              row, error) &&
             read_bounded_int(cell, "col", cell_context, 1, k_max_sheet_cells,
                              col, error);
    }

    bool load_sheet_sprite_from_node(const YAML::Node& node,
                                     const SpriteSheet& sheet,
                                     const std::string& context,
                                     SheetSprite& out, std::string& error) {
      if (!node.IsMap() || !node["name"]) {
        error = context + ".name is missing.";
        return false;
      }

      out.name = node["name"].as<std::string>();

      if (!is_valid_sheet_name(out.name)) {
        error = context + ".name must be a short single-line name.";
        return false;
      }

      if (sheet.find_sprite(out.name) != nullptr) {
        error = context + ".name is used twice in this sheet: " + out.name;
        return false;
      }

      return read_sheet_cell(node, "from", context, out.start_row,
                             out.start_col, error) &&
             read_sheet_cell(node, "to", context, out.end_row, out.end_col,
                             error);
    }

    bool load_sprite_sheet_from_node(const YAML::Node& node,
                                     const SpriteSheetLibrary& library,
                                     const std::string& context,
                                     SpriteSheet& out, std::string& error) {
      if (!node.IsMap() || !node["name"]) {
        error = context + ".name is missing.";
        return false;
      }

      out.name = node["name"].as<std::string>();

      if (!is_valid_sheet_name(out.name)) {
        error = context + ".name must be a short single-line name.";
        return false;
      }

      if (library.find_sheet(out.name) != nullptr) {
        error = context + ".name is used twice: " + out.name;
        return false;
      }

      if (!node["image"]) {
        error = context + ".image is missing.";
        return false;
      }

      out.image = node["image"].as<std::string>();

      if (!is_valid_sheet_image_name(out.image)) {
        error = context + ".image must be the name of a .png file.";
        return false;
      }

      if (!read_bounded_int(node, "width", context, 1, k_max_sheet_pixels,
                            out.width, error) ||
          !read_bounded_int(node, "height", context, 1, k_max_sheet_pixels,
                            out.height, error) ||
          !read_bounded_int(node, "cells_x", context, 1, k_max_sheet_cells,
                            out.cells_x, error) ||
          !read_bounded_int(node, "cells_y", context, 1, k_max_sheet_cells,
                            out.cells_y, error) ||
          !read_bounded_int(node, "gap", context, 0, k_max_sheet_gap, out.gap,
                            error)) {
        return false;
      }

      const YAML::Node sprites = node["sprites"];

      if (!sprites) {
        return true;
      }

      if (!sprites.IsSequence()) {
        error = context + ".sprites is not a list.";
        return false;
      }

      if (sprites.size() > k_max_sprites_per_sheet) {
        error = context + ".sprites has more than " +
                std::to_string(k_max_sprites_per_sheet) + " entries.";
        return false;
      }

      for (std::size_t i = 0; i < sprites.size(); ++i) {
        SheetSprite sprite{};

        if (!load_sheet_sprite_from_node(sprites[i], out,
                                         context + ".sprites[" +
                                             std::to_string(i) + "]",
                                         sprite, error)) {
          return false;
        }

        out.sprites.push_back(std::move(sprite));
      }

      return true;
    }

    bool load_sprite_sheets_from_node(const YAML::Node& root,
                                      SpriteSheetLibrary& out,
                                      std::string& error) {
      out = {};

      const YAML::Node node = root["sprite_sheets"];
      if (!node) {
        return true;
      }

      if (!node.IsSequence()) {
        error = "sprite_sheets is not a list.";
        return false;
      }

      if (node.size() > k_max_sprite_sheets) {
        error = "sprite_sheets has more than " +
                std::to_string(k_max_sprite_sheets) + " entries.";
        return false;
      }

      for (std::size_t i = 0; i < node.size(); ++i) {
        SpriteSheet sheet{};

        if (!load_sprite_sheet_from_node(
                node[i], out, "sprite_sheets[" + std::to_string(i) + "]", sheet,
                error)) {
          return false;
        }

        out.sheets.push_back(std::move(sheet));
      }

      return true;
    }

    bool object_is_persistable(const GameObject& object) noexcept {
      return object.identity.type != GameObjectType::Runtime &&
             object.behaviour.persistent;
    }

    YAML::Node make_object_node(const GameObject& object) {
      YAML::Node node;
      node["id"] = object.identity.id;
      node["name"] = object.identity.name;
      node["type"] = to_string(object.identity.type);
      node["active"] = object.lifecycle.active;

      node["semantics"]["concept_id"] = object.semantics.concept_id;

      node["transform"]["x"] = object.transform.x;
      node["transform"]["y"] = object.transform.y;
      node["transform"]["rotation_degrees"] = object.transform.rotation_degrees;

      node["size"]["width"] = object.size.width;
      node["size"]["height"] = object.size.height;

      node["collision"]["solid"] = object.collision.solid;

      node["render"]["type"] = to_string(object.render.type);
      node["render"]["anchor"] = to_string(object.render.anchor);
      node["render"]["visible"] = object.render.visible;
      node["render"]["z_index"] = object.render.z_index;

      switch (object.render.type) {
      case RenderType::Rectangle: {
        YAML::Node colour;
        colour.push_back(object.render.rectangle.color[0]);
        colour.push_back(object.render.rectangle.color[1]);
        colour.push_back(object.render.rectangle.color[2]);
        node["render"]["rectangle"]["colour"] = colour;
        break;
      }
      case RenderType::Sprite:
        node["render"]["sprite"]["sprite_key"] =
            object.render.sprite.sprite_key;
        node["render"]["sprite"]["flip_x"] = object.render.sprite.flip_x;
        break;
      case RenderType::Text: {
        YAML::Node colour;
        colour.push_back(object.render.text.color[0]);
        colour.push_back(object.render.text.color[1]);
        colour.push_back(object.render.text.color[2]);
        node["render"]["text"]["text"] = object.render.text.text;
        node["render"]["text"]["font_key"] = object.render.text.font_key;
        node["render"]["text"]["size_px"] = object.render.text.size_px;
        node["render"]["text"]["colour"] = colour;
        break;
      }
      case RenderType::SpriteSheet:
        node["render"]["sprite_sheet"]["sheet"] =
            object.render.sprite_sheet.sheet;
        node["render"]["sprite_sheet"]["sprite"] =
            object.render.sprite_sheet.sprite;
        node["render"]["sprite_sheet"]["frames_per_second"] =
            object.render.sprite_sheet.frames_per_second;
        node["render"]["sprite_sheet"]["loop"] =
            object.render.sprite_sheet.loop;
        node["render"]["sprite_sheet"]["flip_x"] =
            object.render.sprite_sheet.flip_x;
        break;
      }

      node["editor"]["selectable"] = object.editor.selectable;
      node["editor"]["renameable"] = object.editor.renameable;
      node["editor"]["movable"] = object.editor.movable;
      node["editor"]["deletable"] = object.editor.deletable;
      node["editor"]["cloneable"] = object.editor.cloneable;

      node["runtime"]["persistent"] = object.behaviour.persistent;
      node["runtime"]["behaviour"] = object.behaviour.id;

      return node;
    }

    bool load_object_size_from_node(const YAML::Node& node, GameObject& object,
                                    std::string& error) {
      const YAML::Node size = node["size"];
      if (!size || !size.IsMap()) {
        error = "Object is missing size.";
        return false;
      }

      if (!read_required_int(size, "width", object.size.width) ||
          !read_required_int(size, "height", object.size.height)) {
        error = "Object size is incomplete.";
        return false;
      }

      return true;
    }

    bool load_object_semantics_from_node(const YAML::Node& node,
                                         GameObject& object,
                                         std::string& error) {
      const YAML::Node semantics = node["semantics"];
      if (!semantics || !semantics.IsMap() || !semantics["concept_id"]) {
        error = "Object is missing semantics.concept_id.";
        return false;
      }

      object.semantics.concept_id = semantics["concept_id"].as<std::string>();
      return true;
    }

    bool load_object_collision_from_node(const YAML::Node& node,
                                         GameObject& object,
                                         std::string& error) {
      const YAML::Node collision = node["collision"];
      if (!collision || !collision.IsMap()) {
        error = "Object is missing collision.";
        return false;
      }

      if (!read_required_bool(collision, "solid", object.collision.solid)) {
        error = "Object collision is incomplete.";
        return false;
      }

      return true;
    }

    bool has_control_character(const std::string& text) noexcept {
      return std::any_of(text.begin(), text.end(), [](char character) {
        const auto code = static_cast<unsigned char>(character);
        return code < 0x20 || code == 0x7f;
      });
    }

    bool load_object_text_from_node(const YAML::Node& render,
                                    GameObject& object, std::string& error) {
      const YAML::Node text = render["text"];
      if (!text || !text.IsMap()) {
        error = "Object text render data is missing.";
        return false;
      }

      if (!text["text"]) {
        error = "Object text.text is missing.";
        return false;
      }

      const std::string content = text["text"].as<std::string>();

      if (content.size() > k_max_text_length) {
        error = "Object text.text is longer than " +
                std::to_string(k_max_text_length) + " bytes.";
        return false;
      }

      if (has_control_character(content)) {
        error = "Object text.text must be a single line with no control "
                "characters.";
        return false;
      }

      if (!text["font_key"]) {
        error = "Object text.font_key is missing.";
        return false;
      }

      const std::string font_key = text["font_key"].as<std::string>();

      if (find_font_resource(font_key) == nullptr) {
        error = "Object text.font_key is not defined: " + font_key;
        return false;
      }

      int size_px = 0;
      if (!read_required_int(text, "size_px", size_px)) {
        error = "Object text.size_px is missing.";
        return false;
      }

      const YAML::Node colour = text["colour"];
      if (!colour || !colour.IsSequence() || colour.size() != 3) {
        error = "Object text.colour must be a 3-item sequence.";
        return false;
      }

      float channels[3] = {};
      for (std::size_t i = 0; i < 3; ++i) {
        channels[i] = colour[i].as<float>();

        if (!std::isfinite(channels[i])) {
          error = "Object text.colour must contain finite numbers.";
          return false;
        }
      }

      object.render.text.text = content;
      object.render.text.font_key = font_key;
      object.render.text.size_px =
          std::clamp(size_px, k_min_text_size, k_max_text_size);

      for (std::size_t i = 0; i < 3; ++i) {
        object.render.text.color[i] = std::clamp(channels[i], 0.0f, 1.0f);
      }

      return true;
    }

    bool load_object_sprite_sheet_from_node(const YAML::Node& render,
                                            GameObject& object,
                                            std::string& error) {
      const YAML::Node visual = render["sprite_sheet"];
      if (!visual || !visual.IsMap()) {
        error = "Object sprite sheet render data is missing.";
        return false;
      }

      if (!visual["sheet"] || !visual["sprite"]) {
        error = "Object sprite_sheet.sheet and sprite_sheet.sprite are "
                "required.";
        return false;
      }

      const std::string sheet = visual["sheet"].as<std::string>();
      const std::string sprite = visual["sprite"].as<std::string>();

      if (!is_valid_sheet_name_or_empty(sheet) ||
          !is_valid_sheet_name_or_empty(sprite)) {
        error = "Object sprite_sheet.sheet and sprite_sheet.sprite must be "
                "short single-line names.";
        return false;
      }

      float frames_per_second = k_default_frames_per_second;

      if (visual["frames_per_second"]) {
        frames_per_second = visual["frames_per_second"].as<float>();

        if (!std::isfinite(frames_per_second)) {
          error = "Object sprite_sheet.frames_per_second must be a finite "
                  "number.";
          return false;
        }
      }

      object.render.sprite_sheet.sheet = sheet;
      object.render.sprite_sheet.sprite = sprite;
      object.render.sprite_sheet.frames_per_second = std::clamp(
          frames_per_second, k_min_frames_per_second, k_max_frames_per_second);
      object.render.sprite_sheet.loop =
          visual["loop"] ? visual["loop"].as<bool>() : true;
      object.render.sprite_sheet.flip_x =
          visual["flip_x"] ? visual["flip_x"].as<bool>() : false;
      return true;
    }

    bool load_object_render_from_node(const YAML::Node& node,
                                      GameObject& object, std::string& error) {
      const YAML::Node render = node["render"];
      if (!render || !render.IsMap()) {
        error = "Object is missing render.";
        return false;
      }

      if (!parse_render_type(render["type"], object.render.type)) {
        error = "Object render.type is invalid.";
        return false;
      }

      if (!parse_render_anchor(render["anchor"], object.render.anchor)) {
        error = "Object render.anchor must be world or camera.";
        return false;
      }

      if (!read_required_bool(render, "visible", object.render.visible)) {
        error = "Object render.visible is missing.";
        return false;
      }

      object.render.z_index =
          render["z_index"] ? render["z_index"].as<int>() : 0;

      switch (object.render.type) {
      case RenderType::Rectangle: {
        const YAML::Node rectangle = render["rectangle"];
        const YAML::Node colour =
            rectangle ? rectangle["colour"] : YAML::Node{};

        if (!colour || !colour.IsSequence() || colour.size() != 3) {
          error = "Object rectangle colour must be a 3-item sequence.";
          return false;
        }

        object.render.rectangle.color[0] = colour[0].as<float>();
        object.render.rectangle.color[1] = colour[1].as<float>();
        object.render.rectangle.color[2] = colour[2].as<float>();
        break;
      }

      case RenderType::Sprite: {
        const YAML::Node sprite = render["sprite"];
        if (!sprite || !sprite.IsMap()) {
          error = "Object sprite render data is missing.";
          return false;
        }

        if (!sprite["sprite_key"]) {
          error = "Object sprite.sprite_key is missing.";
          return false;
        }

        const std::string sprite_key = sprite["sprite_key"].as<std::string>();

        if (find_sprite_resource(sprite_key) == nullptr) {
          error = "Object sprite.sprite_key is not defined: " + sprite_key;
          return false;
        }

        object.render.sprite.sprite_key = sprite_key;
        object.render.sprite.flip_x =
            sprite["flip_x"] ? sprite["flip_x"].as<bool>() : false;
        break;
      }

      case RenderType::Text:
        if (!load_object_text_from_node(render, object, error)) {
          return false;
        }
        break;

      case RenderType::SpriteSheet:
        if (!load_object_sprite_sheet_from_node(render, object, error)) {
          return false;
        }
        break;
      }

      return true;
    }

    bool load_object_editor_from_node(const YAML::Node& node,
                                      GameObject& object, std::string& error) {
      const YAML::Node editor = node["editor"];
      if (!editor || !editor.IsMap()) {
        error = "Object is missing editor.";
        return false;
      }

      if (!read_required_bool(editor, "selectable", object.editor.selectable) ||
          !read_required_bool(editor, "renameable", object.editor.renameable) ||
          !read_required_bool(editor, "movable", object.editor.movable) ||
          !read_required_bool(editor, "deletable", object.editor.deletable) ||
          !read_required_bool(editor, "cloneable", object.editor.cloneable)) {
        error = "Object editor flags are incomplete.";
        return false;
      }

      return true;
    }

    bool load_object_behaviour_from_node(const YAML::Node& node,
                                         GameObject& object,
                                         std::string& error) {
      const YAML::Node runtime = node["runtime"];
      if (!runtime || !runtime.IsMap()) {
        error = "Object is missing runtime.";
        return false;
      }

      if (!read_required_bool(runtime, "persistent",
                              object.behaviour.persistent)) {
        error = "Object runtime.persistent is missing.";
        return false;
      }

      if (!runtime["behaviour"]) {
        error = "Object runtime.behaviour is missing.";
        return false;
      }

      object.behaviour.id = runtime["behaviour"].as<std::string>();
      return true;
    }

    bool load_object_from_node(const YAML::Node& node, GameObject& object,
                               std::string& error) {
      if (!node.IsMap()) {
        error = "Object entry is not a map.";
        return false;
      }

      if (!read_required_uint(node, "id", object.identity.id)) {
        error = "Object id is missing.";
        return false;
      }

      object.identity.name = node["name"].as<std::string>();

      if (!parse_game_object_type(node["type"], object.identity.type)) {
        error = "Object type is invalid.";
        return false;
      }

      if (!read_required_bool(node, "active", object.lifecycle.active)) {
        error = "Object active flag is missing.";
        return false;
      }

      if (!load_object_semantics_from_node(node, object, error)) {
        return false;
      }

      const YAML::Node transform = node["transform"];
      if (!transform || !transform.IsMap()) {
        error = "Object is missing transform.";
        return false;
      }

      if (!read_required_float(transform, "x", object.transform.x) ||
          !read_required_float(transform, "y", object.transform.y)) {
        error = "Object transform is incomplete.";
        return false;
      }

      object.transform.rotation_degrees =
          transform["rotation_degrees"]
              ? transform["rotation_degrees"].as<float>()
              : 0.0f;

      if (!load_object_size_from_node(node, object, error)) {
        return false;
      }

      if (!load_object_collision_from_node(node, object, error)) {
        return false;
      }

      if (!load_object_render_from_node(node, object, error)) {
        return false;
      }

      if (object.anchored_to_camera() && object.collision.solid) {
        error = "A camera-anchored object cannot be solid.";
        return false;
      }

      if (!load_object_editor_from_node(node, object, error)) {
        return false;
      }

      if (!load_object_behaviour_from_node(node, object, error)) {
        return false;
      }

      object.runtime = {};

      return true;
    }

  } // namespace

  void SceneSerializer::save_to_node(const SceneState& state,
                                     YAML::Node& root) {
    root["scene"]["next_object_id"] = state.world.objects.next_id();

    root["options"]["highlight_selected"] =
        state.editor.scene_options.highlight_selected;

    root["background"] = make_background_node(state.background);
    root["sprite_sheets"] = make_sprite_sheets_node(state.sprite_sheets);
    EventBindingsSerializer::save_to_node(state.event_bindings, root);

    YAML::Node objects = YAML::Node(YAML::NodeType::Sequence);

    for (const auto& object : state.world.objects.objects()) {
      if (!object_is_persistable(object)) {
        continue;
      }

      objects.push_back(make_object_node(object));
    }

    root["objects"] = objects;
  }

  bool SceneSerializer::load_from_node(SceneState& state,
                                       const YAML::Node& root,
                                       std::string& error) {
    const YAML::Node scene = root["scene"];
    const YAML::Node options = root["options"];
    const YAML::Node objects = root["objects"];

    if (!scene || !options || !objects || !objects.IsSequence()) {
      error = "Save file is missing required generic scene sections.";
      return false;
    }

    LoadedSceneState loaded{};

    GameObjectId loaded_next_id = 1;

    if (!read_required_uint(scene, "next_object_id", loaded_next_id)) {
      error = "scene.next_object_id is missing.";
      return false;
    }

    if (!read_required_bool(options, "highlight_selected",
                            loaded.highlight_selected)) {
      error = "options.highlight_selected is missing.";
      return false;
    }

    if (!load_background_from_node(root, loaded.background, error)) {
      return false;
    }

    if (!load_sprite_sheets_from_node(root, loaded.sprite_sheets, error)) {
      return false;
    }

    if (!EventBindingsSerializer::load_from_node(root, loaded.event_bindings,
                                                 error)) {
      return false;
    }

    for (const auto& entry : objects) {
      GameObject object{};

      if (!load_object_from_node(entry, object, error)) {
        return false;
      }

      if (!object_is_persistable(object)) {
        error = "Save file contains a non-persistable runtime object.";
        return false;
      }

      if (!loaded.objects.add_loaded_object(object)) {
        error = "Failed to restore object. Duplicate or invalid id.";
        return false;
      }
    }

    if (loaded.objects.empty()) {
      error = "Save file contains no objects.";
      return false;
    }

    GameObjectId max_loaded_id = k_invalid_game_object_id;

    for (const auto& object : loaded.objects.objects()) {
      if (object.identity.id > max_loaded_id) {
        max_loaded_id = object.identity.id;
      }
    }

    if (loaded_next_id <= max_loaded_id) {
      loaded_next_id = max_loaded_id + 1;
    }

    loaded.objects.set_next_id(loaded_next_id);

    if (!loaded.objects.empty()) {
      loaded.selected_id = loaded.objects.objects().front().identity.id;
    }

    state.world.objects = std::move(loaded.objects);
    state.editor.selection.set_selected_id(state.world.objects,
                                           loaded.selected_id);
    state.editor.scene_options.highlight_selected = loaded.highlight_selected;
    state.background = std::move(loaded.background);
    state.sprite_sheets = std::move(loaded.sprite_sheets);
    state.event_bindings = std::move(loaded.event_bindings);

    return true;
  }
} // namespace prune
