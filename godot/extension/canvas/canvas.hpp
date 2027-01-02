#pragma once

#include <SDL3/SDL.h>

#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/rid.hpp>
#include <godot_cpp/variant/transform2d.hpp>

#include <vector>

/// What the functions of SDL.h draw on: items of Godot's canvas inside another one. A new one is begun whenever what is
/// drawn needs another way of blending, filter or clip, so what is drawn later still lies over what was drawn before.
struct SDL_Renderer {
    explicit SDL_Renderer(godot::RID parent);
    ~SDL_Renderer();
    SDL_Renderer(const SDL_Renderer&) = delete;
    SDL_Renderer& operator=(const SDL_Renderer&) = delete;

    /// Begins a picture. `field` is where the game's 600 x 900 units go, and `all` what is seen: both in pixels.
    void begin(const godot::Rect2& field, const godot::Rect2& all);
    /// Hides the items that it didn't need.
    void end();
    /// The item to draw on now.
    godot::RID item(SDL_BlendMode blend, SDL_ScaleMode filter);
    [[nodiscard]] godot::Rect2 scaled(const SDL_FRect& r) const;

    struct Item {
        godot::RID rid;
        SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
        SDL_ScaleMode filter = SDL_SCALEMODE_LINEAR;
        bool clipped = false;
    };
    godot::RID parent;
    godot::RID add_shader, cover_shader;
    godot::RID adds, covers;  // materials: light, and a picture whose colours are already times how much they cover
    std::vector<Item> items;
    std::size_t used = 0;
    float base = 1.0f;
    float x = 1.0f, y = 1.0f;  // the scale that is set
    godot::Vector2 origin;  // of the field, in pixels. What follows is from there
    godot::Rect2 field;
    godot::Rect2 all;  // what is seen: wider or taller than the field
    bool clipped = false;
    bool fresh = true;  // the next thing drawn needs an item of its own
    godot::Rect2 clip;
    godot::Color colour;
    SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
};

/// The picture of a viewport of Godot's on it, with what is light in it added.
void draw_picture(SDL_Renderer& on, godot::RID texture, const godot::Rect2& at);
