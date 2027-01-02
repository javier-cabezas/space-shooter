#pragma once

// The part of SDL that src/platform draws the HUD and the screens with, drawn by Godot instead (canvas.cpp). It is here
// so that both versions of the game share those files for as long as there are two. Only what they use is declared.

#include <cstddef>
#include <cstdint>

using Uint8 = std::uint8_t;
using Uint32 = std::uint32_t;
using SDL_JoystickID = Uint32;
struct SDL_Gamepad;
struct SDL_Event;
struct SDL_Renderer;

struct SDL_Color {
    Uint8 r, g, b, a;
};
struct SDL_FColor {
    float r, g, b, a;
};
struct SDL_FPoint {
    float x, y;
};
struct SDL_Rect {
    int x, y, w, h;
};
struct SDL_FRect {
    float x, y, w, h;
};
struct SDL_Vertex {
    SDL_FPoint position;
    SDL_FColor color;
    SDL_FPoint tex_coord;
};
struct SDL_Surface {
    int w, h, pitch;
    void* pixels;
};
struct SDL_Texture {
    int w, h;
};

enum SDL_BlendMode { SDL_BLENDMODE_BLEND, SDL_BLENDMODE_ADD };
enum SDL_FlipMode { SDL_FLIP_NONE, SDL_FLIP_VERTICAL };
enum SDL_ScaleMode { SDL_SCALEMODE_NEAREST, SDL_SCALEMODE_LINEAR };
enum SDL_PixelFormat { SDL_PIXELFORMAT_RGBA32 };
enum SDL_TextureAccess { SDL_TEXTUREACCESS_STATIC };
enum SDL_LogCategory { SDL_LOG_CATEGORY_APPLICATION };
enum SDL_GamepadButtonLabel {
    SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN,
    SDL_GAMEPAD_BUTTON_LABEL_A,
    SDL_GAMEPAD_BUTTON_LABEL_B,
    SDL_GAMEPAD_BUTTON_LABEL_X,
    SDL_GAMEPAD_BUTTON_LABEL_Y,
    SDL_GAMEPAD_BUTTON_LABEL_CROSS,
    SDL_GAMEPAD_BUTTON_LABEL_CIRCLE,
    SDL_GAMEPAD_BUTTON_LABEL_SQUARE,
    SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE
};

const char* SDL_GetError();
void SDL_LogError(int category, const char* format, ...);
/// A file of res://baked/screens.
void* SDL_LoadFile(const char* file, std::size_t* size);
void SDL_free(void* memory);

SDL_Surface* SDL_CreateSurface(int width, int height, SDL_PixelFormat format);
void SDL_DestroySurface(SDL_Surface* surface);
constexpr bool SDL_MUSTLOCK(const SDL_Surface*) { return false; }
constexpr bool SDL_LockSurface(SDL_Surface*) { return true; }
constexpr void SDL_UnlockSurface(SDL_Surface*) {}

SDL_Texture* SDL_CreateTexture(SDL_Renderer* renderer, SDL_PixelFormat format, SDL_TextureAccess access, int w, int h);
void SDL_DestroyTexture(SDL_Texture* texture);
bool SDL_UpdateTexture(SDL_Texture* texture, const SDL_Rect* rect, const void* pixels, int pitch);
bool SDL_GetTextureSize(SDL_Texture* texture, float* w, float* h);
bool SDL_SetTextureBlendMode(SDL_Texture* texture, SDL_BlendMode mode);
bool SDL_SetTextureScaleMode(SDL_Texture* texture, SDL_ScaleMode mode);
bool SDL_SetTextureColorMod(SDL_Texture* texture, Uint8 r, Uint8 g, Uint8 b);
bool SDL_SetTextureAlphaMod(SDL_Texture* texture, Uint8 alpha);
bool SDL_SetTextureColorModFloat(SDL_Texture* texture, float r, float g, float b);
bool SDL_SetTextureAlphaModFloat(SDL_Texture* texture, float alpha);

bool SDL_GetRenderScale(SDL_Renderer* renderer, float* x, float* y);
bool SDL_SetRenderScale(SDL_Renderer* renderer, float x, float y);
bool SDL_SetRenderClipRect(SDL_Renderer* renderer, const SDL_Rect* rect);
bool SDL_SetRenderDrawBlendMode(SDL_Renderer* renderer, SDL_BlendMode mode);
bool SDL_SetRenderDrawColor(SDL_Renderer* renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a);
bool SDL_SetRenderDrawColorFloat(SDL_Renderer* renderer, float r, float g, float b, float a);
bool SDL_RenderClear(SDL_Renderer* renderer);
bool SDL_RenderFillRect(SDL_Renderer* renderer, const SDL_FRect* rect);
bool SDL_RenderFillRects(SDL_Renderer* renderer, const SDL_FRect* rects, int count);
bool SDL_RenderRect(SDL_Renderer* renderer, const SDL_FRect* rect);
bool SDL_RenderLine(SDL_Renderer* renderer, float x1, float y1, float x2, float y2);
bool SDL_RenderLines(SDL_Renderer* renderer, const SDL_FPoint* points, int count);
bool SDL_RenderTexture(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_FRect* from, const SDL_FRect* to);
bool SDL_RenderTextureRotated(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_FRect* from, const SDL_FRect* to,
                              double angle, const SDL_FPoint* centre, SDL_FlipMode flip);
bool SDL_RenderGeometry(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Vertex* vertices, int count,
                        const int* indices, int index_count);
