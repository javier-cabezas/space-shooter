#pragma once

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <memory>
#include <optional>

#include "canvas/canvas.hpp"
#include "flight.hpp"
#include "platform/renderer.hpp"

/// The game's HUD and every screen of it, drawn by the SDL version's own code on Godot's canvas. What is behind them is
/// the 3D scene, and so is the ship on the hangar's turntable, which comes in as a picture.
class ShooterScreens : public godot::Control {
    GDCLASS(ShooterScreens, godot::Control)

public:
    ~ShooterScreens() override;
    void set_flight(ShooterFlight* flight) { flight_ = flight; }
    /// What the turntable's ship is seen in, a square of 220 units with the ship in the middle, for a ship drawn at scale 1.
    void set_turntable(const godot::Ref<godot::Texture2D>& picture) { ship_ = picture; }
    /// Which buttons to name: those of a pad or the keyboard's, of which family (see Prompts), and the labels of the lower,
    /// the right and the upper one of the four (SDL_GamepadButtonLabel).
    void set_prompts(bool pad, int family, int south, int east, int north);
    /// Draws it all afresh. `field` is where the field's 600 x 900 units go, in this control.
    void render(const godot::Rect2& field);
    /// What ship was on the turntable, with which engine colour, and how many pixels wide its picture is. Empty if there was none.
    [[nodiscard]] godot::Dictionary turntable() const;

protected:
    static void _bind_methods();

private:
    ShooterFlight* flight_ = nullptr;
    std::unique_ptr<SDL_Renderer> canvas_;
    std::optional<shooter::Renderer> renderer_;
    shooter::Prompts prompts_;
    godot::Ref<godot::Texture2D> ship_;
    godot::Dictionary shown_;
};
