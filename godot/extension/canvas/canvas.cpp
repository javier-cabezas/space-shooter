#include "canvas.hpp"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <string>

using namespace godot;

namespace {

/// A texture of Godot's. Callers only see the part that SDL.h declares.
struct Picture final : SDL_Texture {
    RID rid;
    SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
    SDL_ScaleMode filter = SDL_SCALEMODE_LINEAR;
    Color tint{1, 1, 1, 1};
};

Picture& mine(SDL_Texture* t) { return *static_cast<Picture*>(t); }
RenderingServer& server() { return *RenderingServer::get_singleton(); }

std::string& last_error() {
    static std::string text;
    return text;
}

}  // namespace

// ---------------------------------------------------------------- what is drawn on

SDL_Renderer::SDL_Renderer(RID on) : parent(on) {
    const auto make = [](RID& shader, RID& material, const char* mode) {
        shader = server().shader_create();
        server().shader_set_code(shader, String("shader_type canvas_item;\nrender_mode unshaded, ") + mode + ";\n");
        material = server().material_create();
        server().material_set_shader(material, shader);
    };
    make(add_shader, adds, "blend_add");
    make(cover_shader, covers, "blend_premul_alpha");
}

SDL_Renderer::~SDL_Renderer() {
    if (RenderingServer::get_singleton() == nullptr) {
        return;
    }
    for (const Item& i : items) {
        server().free_rid(i.rid);
    }
    for (const RID& rid : {adds, covers, add_shader, cover_shader}) {
        server().free_rid(rid);
    }
}

void SDL_Renderer::begin(const Rect2& field_, const Rect2& all_) {
    origin = field_.position;
    field = {Vector2(), field_.size};
    all = {all_.position - origin, all_.size};
    base = static_cast<float>(field.size.x) / 600.0f;
    x = y = 1.0f;
    used = 0;
    clipped = false;
    fresh = true;
}

void SDL_Renderer::end() {
    for (std::size_t i = used; i < items.size(); ++i) {
        server().canvas_item_clear(items[i].rid);
    }
}

RID SDL_Renderer::item(SDL_BlendMode mode, SDL_ScaleMode filter) {
    if (!fresh && used > 0 && items[used - 1].blend == mode && items[used - 1].filter == filter && items[used - 1].clipped == clipped) {
        return items[used - 1].rid;
    }
    if (used == items.size()) {
        Item made;
        made.rid = server().canvas_item_create();
        server().canvas_item_set_parent(made.rid, parent);
        server().canvas_item_set_draw_index(made.rid, static_cast<int32_t>(used));
        server().canvas_item_set_default_texture_repeat(made.rid, RenderingServer::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED);
        items.push_back(made);
    }
    Item& next = items[used++];
    next.blend = mode;
    next.filter = filter;
    next.clipped = clipped;
    fresh = false;
    server().canvas_item_clear(next.rid);
    server().canvas_item_set_material(next.rid, mode == SDL_BLENDMODE_ADD ? adds : RID());
    server().canvas_item_set_default_texture_filter(next.rid, filter == SDL_SCALEMODE_NEAREST ? RenderingServer::CANVAS_ITEM_TEXTURE_FILTER_NEAREST
                                                                                              : RenderingServer::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS);
    server().canvas_item_set_transform(next.rid, Transform2D(0.0f, origin));
    server().canvas_item_set_custom_rect(next.rid, clipped, clip);
    server().canvas_item_set_clip(next.rid, clipped);
    return next.rid;
}

Rect2 SDL_Renderer::scaled(const SDL_FRect& r) const {
    const float sx = base * x;
    const float sy = base * y;
    return {r.x * sx, r.y * sy, r.w * sx, r.h * sy};
}

void draw_picture(SDL_Renderer& on, RID texture, const Rect2& at) {
    on.fresh = true;
    const RID item = on.item(SDL_BLENDMODE_BLEND, SDL_SCALEMODE_LINEAR);
    server().canvas_item_set_material(item, on.covers);
    server().canvas_item_add_texture_rect(item, at, texture);
    on.fresh = true;
}

// ---------------------------------------------------------------- files and memory

const char* SDL_GetError() { return last_error().c_str(); }

void SDL_LogError(int, const char* format, ...) {
    std::array<char, 512> text{};
    va_list values;
    va_start(values, format);
    std::vsnprintf(text.data(), text.size(), format, values);
    va_end(values);
    UtilityFunctions::push_error(String::utf8(text.data()));
}

void* SDL_LoadFile(const char* file, std::size_t* size) {
    // Godot would keep only its own copy of a picture in a finished game, so each has another ending there.
    const String path = String("res://baked/screens/") + String::utf8(file).replace("\\", "/") + ".bin";
    const PackedByteArray bytes = FileAccess::get_file_as_bytes(path);
    if (bytes.is_empty()) {
        last_error() = "no such file";
        return nullptr;
    }
    const auto count = static_cast<std::size_t>(bytes.size());
    void* memory = std::malloc(count + 1);
    std::memcpy(memory, bytes.ptr(), count);
    static_cast<char*>(memory)[count] = '\0';
    *size = count;
    return memory;
}

void SDL_free(void* memory) { std::free(memory); }

SDL_Surface* SDL_CreateSurface(int width, int height, SDL_PixelFormat) {
    return new SDL_Surface{width, height, width * 4, std::calloc(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 4)};
}

void SDL_DestroySurface(SDL_Surface* surface) {
    std::free(surface->pixels);
    delete surface;
}

// ---------------------------------------------------------------- textures

SDL_Texture* SDL_CreateTexture(SDL_Renderer*, SDL_PixelFormat, SDL_TextureAccess, int w, int h) {
    auto* made = new Picture;
    made->w = w;
    made->h = h;
    return made;
}

void SDL_DestroyTexture(SDL_Texture* texture) {
    if (texture == nullptr) {
        return;
    }
    if (mine(texture).rid.is_valid() && RenderingServer::get_singleton() != nullptr) {
        server().free_rid(mine(texture).rid);
    }
    delete &mine(texture);
}

bool SDL_UpdateTexture(SDL_Texture* texture, const SDL_Rect*, const void* pixels, int pitch) {
    Picture& p = mine(texture);
    PackedByteArray bytes;
    bytes.resize(static_cast<std::int64_t>(pitch) * p.h);
    std::memcpy(bytes.ptrw(), pixels, static_cast<std::size_t>(bytes.size()));
    const Ref<Image> image = Image::create_from_data(p.w, p.h, false, Image::FORMAT_RGBA8, bytes);
    if (p.h > 32) {  // not the font, which is never drawn smaller
        image->generate_mipmaps();
    }
    p.rid = server().texture_2d_create(image);
    return p.rid.is_valid();
}

bool SDL_GetTextureSize(SDL_Texture* texture, float* w, float* h) {
    *w = static_cast<float>(texture->w);
    *h = static_cast<float>(texture->h);
    return true;
}

bool SDL_SetTextureBlendMode(SDL_Texture* texture, SDL_BlendMode mode) {
    mine(texture).blend = mode;
    return true;
}

bool SDL_SetTextureScaleMode(SDL_Texture* texture, SDL_ScaleMode mode) {
    mine(texture).filter = mode;
    return true;
}

bool SDL_SetTextureColorMod(SDL_Texture* texture, Uint8 r, Uint8 g, Uint8 b) {
    return SDL_SetTextureColorModFloat(texture, static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f);
}

bool SDL_SetTextureAlphaMod(SDL_Texture* texture, Uint8 alpha) { return SDL_SetTextureAlphaModFloat(texture, static_cast<float>(alpha) / 255.0f); }

bool SDL_SetTextureColorModFloat(SDL_Texture* texture, float r, float g, float b) {
    Color& tint = mine(texture).tint;
    tint = {r, g, b, tint.a};
    return true;
}

bool SDL_SetTextureAlphaModFloat(SDL_Texture* texture, float alpha) {
    mine(texture).tint.a = alpha;
    return true;
}

// ---------------------------------------------------------------- drawing

bool SDL_GetRenderScale(SDL_Renderer* r, float* x, float* y) {
    *x = r->x;
    *y = r->y;
    return true;
}

bool SDL_SetRenderScale(SDL_Renderer* r, float x, float y) {
    r->x = x;
    r->y = y;
    return true;
}

bool SDL_SetRenderClipRect(SDL_Renderer* r, const SDL_Rect* rect) {
    r->clipped = rect != nullptr;
    r->fresh = true;
    if (rect != nullptr) {
        r->clip = r->scaled({static_cast<float>(rect->x), static_cast<float>(rect->y), static_cast<float>(rect->w), static_cast<float>(rect->h)});
    }
    return true;
}

bool SDL_SetRenderDrawBlendMode(SDL_Renderer* r, SDL_BlendMode mode) {
    r->blend = mode;
    return true;
}

bool SDL_SetRenderDrawColor(SDL_Renderer* r, Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha) {
    return SDL_SetRenderDrawColorFloat(r, static_cast<float>(red) / 255.0f, static_cast<float>(green) / 255.0f, static_cast<float>(blue) / 255.0f,
                                       static_cast<float>(alpha) / 255.0f);
}

bool SDL_SetRenderDrawColorFloat(SDL_Renderer* r, float red, float green, float blue, float alpha) {
    r->colour = {red, green, blue, alpha};
    return true;
}

bool SDL_RenderClear(SDL_Renderer*) { return true; }  // what is behind it is Godot's

bool SDL_RenderFillRect(SDL_Renderer* r, const SDL_FRect* rect) {
    if (rect->w > 0.0f && rect->h > 0.0f) {
        Rect2 at = r->scaled(*rect);
        if (at.grow(1.0f).encloses(r->field)) {  // it dims all there is to see, not only the field
            at = at.merge(r->all);
        }
        server().canvas_item_add_rect(r->item(r->blend, SDL_SCALEMODE_LINEAR), at, r->colour);
    }
    return true;
}

bool SDL_RenderFillRects(SDL_Renderer* r, const SDL_FRect* rects, int count) {
    for (int i = 0; i < count; ++i) {
        SDL_RenderFillRect(r, rects + i);
    }
    return true;
}

bool SDL_RenderRect(SDL_Renderer* r, const SDL_FRect* rect) {
    // Lines are a unit wide, inside it.
    const SDL_FRect& a = *rect;
    const std::array<SDL_FRect, 4> sides{{{a.x, a.y, a.w, 1.0f}, {a.x, a.y + a.h - 1.0f, a.w, 1.0f}, {a.x, a.y + 1.0f, 1.0f, a.h - 2.0f}, {a.x + a.w - 1.0f, a.y + 1.0f, 1.0f, a.h - 2.0f}}};
    return SDL_RenderFillRects(r, sides.data(), static_cast<int>(sides.size()));
}

bool SDL_RenderLine(SDL_Renderer* r, float x1, float y1, float x2, float y2) {
    if (x1 == x2 || y1 == y2) {
        const SDL_FRect box{std::min(x1, x2), std::min(y1, y2), std::abs(x2 - x1) + 1.0f, std::abs(y2 - y1) + 1.0f};
        return SDL_RenderFillRect(r, &box);
    }
    const Vector2 scale(r->base * r->x, r->base * r->y);
    server().canvas_item_add_line(r->item(r->blend, SDL_SCALEMODE_LINEAR), Vector2(x1 + 0.5f, y1 + 0.5f) * scale, Vector2(x2 + 0.5f, y2 + 0.5f) * scale, r->colour, scale.x, true);
    return true;
}

bool SDL_RenderLines(SDL_Renderer* r, const SDL_FPoint* points, int count) {
    for (int i = 1; i < count; ++i) {
        SDL_RenderLine(r, points[i - 1].x, points[i - 1].y, points[i].x, points[i].y);
    }
    return true;
}

bool SDL_RenderTexture(SDL_Renderer* r, SDL_Texture* texture, const SDL_FRect* from, const SDL_FRect* to) {
    return SDL_RenderTextureRotated(r, texture, from, to, 0.0, nullptr, SDL_FLIP_NONE);
}

bool SDL_RenderTextureRotated(SDL_Renderer* r, SDL_Texture* texture, const SDL_FRect* from, const SDL_FRect* to, double angle,
                              const SDL_FPoint*, SDL_FlipMode flip) {
    const Picture& p = mine(texture);
    const RID item = r->item(p.blend, p.filter);
    const Rect2 part = from != nullptr ? Rect2(from->x, from->y, from->w, from->h) : Rect2(0, 0, static_cast<float>(p.w), static_cast<float>(p.h));
    Rect2 at = r->scaled(to != nullptr ? *to : SDL_FRect{0.0f, 0.0f, 600.0f, 900.0f});
    const bool turned = angle != 0.0;
    if (turned) {
        server().canvas_item_add_set_transform(item, Transform2D(static_cast<float>(angle) * std::numbers::pi_v<float> / 180.0f, at.get_center()));
        at.position = at.size * -0.5f;
    }
    if (flip == SDL_FLIP_VERTICAL) {
        at.size.y = -at.size.y;
    }
    server().canvas_item_add_texture_rect_region(item, at, p.rid, part, p.tint);
    if (turned) {
        server().canvas_item_add_set_transform(item, Transform2D());
    }
    return true;
}

bool SDL_RenderGeometry(SDL_Renderer* r, SDL_Texture* texture, const SDL_Vertex* vertices, int count, const int* indices, int index_count) {
    const Color tint = texture != nullptr ? mine(texture).tint : Color(1, 1, 1, 1);
    PackedVector2Array points;
    PackedVector2Array uvs;
    PackedColorArray colours;
    PackedInt32Array order;
    points.resize(count);
    uvs.resize(count);
    colours.resize(count);
    const Vector2 scale(r->base * r->x, r->base * r->y);
    for (int i = 0; i < count; ++i) {
        const SDL_Vertex& v = vertices[i];
        points.set(i, Vector2(v.position.x, v.position.y) * scale);
        uvs.set(i, Vector2(v.tex_coord.x, v.tex_coord.y));
        colours.set(i, Color(v.color.r, v.color.g, v.color.b, v.color.a) * tint);
    }
    const int corners = indices != nullptr ? index_count : count;
    order.resize(corners);
    for (int i = 0; i < corners; ++i) {
        order.set(i, indices != nullptr ? indices[i] : i);
    }
    const RID item = texture != nullptr ? r->item(mine(texture).blend, mine(texture).filter) : r->item(r->blend, SDL_SCALEMODE_LINEAR);
    server().canvas_item_add_triangle_array(item, order, points, colours, uvs, PackedInt32Array(), PackedFloat32Array(),
                                            texture != nullptr ? mine(texture).rid : RID());
    return true;
}
