#pragma once

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/texture2d.hpp>

#include <string>
#include <string_view>

#include "flight.hpp"

/// The game's HUD, in its own font and where the SDL version has it: 480 x 720 units stretched over the control.
class ShooterHud : public godot::Control {
    GDCLASS(ShooterHud, godot::Control)

public:
    void set_flight(ShooterFlight* flight) { flight_ = flight; }
    void set_pictures(const godot::Ref<godot::Texture2D>& font, const godot::String& letters, const godot::Ref<godot::Texture2D>& sprites);
    /// For the menus, which are drawn in the same font: words with their middle at `x`.
    void text_at(godot::Control* on, const godot::String& words, float x, float y, float pixel, const godot::Color& colour, int align);
    void _draw() override;

protected:
    static void _bind_methods();

private:
    void text(std::string_view words, float x, float y, float pixel, godot::Color colour, godot::CanvasItem* on = nullptr);
    void centred(std::string_view words, float y, float pixel, godot::Color colour);
    void box(float x, float y, float w, float h, godot::Color colour);
    void sprite(std::string_view name, float x, float y, float scale, godot::Color tint = {1, 1, 1, 1});
    void radio(const shooter::MissionState& m, float top);
    void objective(const shooter::World& w);
    void banners(const shooter::World& w);

    ShooterFlight* flight_ = nullptr;
    godot::Ref<godot::Texture2D> font_;
    godot::Ref<godot::Texture2D> sprites_;
    std::string letters_;
};
