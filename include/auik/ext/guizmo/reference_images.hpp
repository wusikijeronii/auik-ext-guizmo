#pragma once

#include <acul/functional/unique_function.hpp>
#include <auik-ext-guizmo/symbol_export.h>
#include <auik/pipelines.hpp>
#include <auik/widgets/widget.hpp>

#define AUIK_TAG_REFERENCE_IMAGES 0xE9AE650Eu

namespace auik::guizmo
{
    class spotlight;

    enum class reference_layout : u8
    {
        free,
        align,
        focus
    };
    enum class reference_option : u8
    {
        foreground = 1,
        tile_h = 2,
        tile_v = 4,
        flip_h = 8,
        flip_v = 16,
        stamp = 32,
        wrap = 64
    };

    struct reference_pose
    {
        f32 degrees = 0.f, scale = 1.f;
    };

    enum class reference_layer : u8
    {
        background,
        wrap,
        foreground
    };

    struct reference_state
    {
        amal::rect normalized{{.2f, .2f}, {.6f, .6f}};
        amal::vec2 shift{0.f};
        bool locked = false, aligned = false;
        bool selected = false, hidden = false;
        reference_pose normal{}, arranged{}, focus_pose{};
        amal::vec2 focus_shift{0.f};
        f32 opacity = 1.f, alignment_scale = 1.f;
        bool available(u32 target) const { return !target || (!hidden && (!view || view == target)); }
        u8 options = u8(reference_option::foreground);
        u32 view = 0;
        reference_layer layer() const
        {
            if (has(reference_option::wrap)) return reference_layer::wrap;
            return has(reference_option::foreground) ? reference_layer::foreground : reference_layer::background;
        }
        bool has(reference_option option) const { return (options & u8(option)) != 0; }
    };

    struct reference_quad
    {
        amal::vec2 center{}, half{}, axis{1.f, 0.f};
    };

    struct reference_selection
    {
        static constexpr u32 mixed_view = ~0u;
        u32 count = 0, locked = 0, view = 0;
        u8 options = 0;
        bool has(reference_option option) const { return (options & u8(option)) != 0; }
        amal::rect bounds{};
        f32 rotation = 0.f, opacity = 0.f;
        bool mixed_space() const { return locked && locked != count; }
    };

    class reference_images final : public widget
    {
    public:
        AUIK_EXT_GUIZMO_EXPORT explicit reference_images(u32 id);
        AUIK_EXT_GUIZMO_EXPORT void add_image(texture_id texture, amal::vec2 dimensions, const reference_state &state);
        void add_missing_image(const reference_state &state, amal::vec2 dimensions = {1.f, 1.f})
        {
            if (dimensions.x <= 0 || dimensions.y <= 0) dimensions = {1.f, 1.f};
            add_image({}, dimensions, state);
            _images.back().missing = true;
        }
        AUIK_EXT_GUIZMO_EXPORT void remove_selected();
        AUIK_EXT_GUIZMO_EXPORT void reset_selection();
        AUIK_EXT_GUIZMO_EXPORT void set_option(reference_option option, bool enabled);
        AUIK_EXT_GUIZMO_EXPORT void set_view(u32 view);
        void restore_state(u32 index, const reference_state &state, reference_layout mode)
        {
            auto &e = _images[index];
            static_cast<reference_state &>(e) = state;
            e.focused = mode == reference_layout::focus && !state.locked;
        }
        void restore_active(u32 index)
        {
            _active = index < count() ? index : 0;
            _anchor = !empty() && _images[_active].selected ? _active : ~0u;
        }
        acul::unique_function<void()> begin_change;
        acul::unique_function<void(bool)> end_change;
        const reference_state &state(u32 index) const { return _images[index]; }
        const reference_quad &quad(u32 index) const { return _images[index].quad; }
        acul::unique_function<amal::rect(u32)> view_bounds;
        acul::unique_function<void(u32, reference_quad &)> project;
        // When the host renders the images, keep only interaction and outlines in AUIK.
        bool external_visual = false;
        // Screen-space vertices borrowed until the next draw or edit. Copy before deferring work.
        textured_vertex_stream_batch_data batch(u32 index) const
        {
            static constexpr textured_vertex_stream_index indices[] = {0, 1, 2, 0, 2, 3};
            const auto &e = _images[index];
            if (!e.drawable) return {};
            return {e.corners, indices, 4, 6, e.texture};
        }
        acul::unique_function<void()> on_drawn;
        AUIK_EXT_GUIZMO_EXPORT void refresh(reference_layout mode);
        void refresh() { refresh(_mode); }
        AUIK_EXT_GUIZMO_EXPORT void set_layout(reference_layout mode, u32 view = 0);
        AUIK_EXT_GUIZMO_EXPORT void adjust_alignment(f32 turns, u32 view = 0);
        AUIK_EXT_GUIZMO_EXPORT f32 alignment_scale(u32 view = 0) const;
        AUIK_EXT_GUIZMO_EXPORT void redraw_projection();
        AUIK_EXT_GUIZMO_EXPORT void set_locked(bool value);
        AUIK_EXT_GUIZMO_EXPORT void select_all(bool value, u32 view = 0);
        acul::unique_function<void()> on_changed;
        AUIK_EXT_GUIZMO_EXPORT reference_selection selection() const;
        AUIK_EXT_GUIZMO_EXPORT void select_image(u32 index, key_mode mods);
        AUIK_EXT_GUIZMO_EXPORT void show_image(u32 index, bool show);
        AUIK_EXT_GUIZMO_EXPORT void show_all(bool show);
        AUIK_EXT_GUIZMO_EXPORT void move_selection(amal::vec2 delta);
        u32 count() const { return u32(_images.size()); }
        texture_id texture(u32 index) const { return _images[index].texture; }
        amal::vec2 dimensions(u32 index) const { return _images[index].dimensions; }
        bool selected(u32 index) const { return _images[index].selected; }
        bool shown(u32 index) const { return !_images[index].hidden; }
        bool locked(u32 index) const { return _images[index].locked; }
        AUIK_EXT_GUIZMO_EXPORT void begin_edit();
        AUIK_EXT_GUIZMO_EXPORT void end_edit(bool cancelled);
        AUIK_EXT_GUIZMO_EXPORT void set_transform(f32 degrees, f32 scale);
        AUIK_EXT_GUIZMO_EXPORT void set_edit_scale(f32 ratio);
        f32 edit_opacity() const { return _edit_opacity; }
        f32 rotation() const { return empty() ? 0.f : transform(_images[_active]).degrees; }
        f32 scale() const { return empty() ? 1.f : transform(_images[_active]).scale; }
        amal::vec2 center() const
        {
            if (empty()) return {};
            const auto &r = _images[_active].bounds;
            return r.offset + r.size * .5f;
        }
        draw_stream *frame_stream = nullptr;
        draw_stream *image_stream = nullptr;
        AUIK_EXT_GUIZMO_EXPORT bool select_at(amal::vec2 screen);
        u32 strip_style = 0;
        f32 opacity() const { return selection().opacity; }
        AUIK_EXT_GUIZMO_EXPORT void set_opacity(f32 value);
        reference_layout layout() const { return _mode; }
        bool empty() const { return _images.empty(); }
        u32 active() const { return _active; }
        f32 dpi = 1.f;
        bool editing = true;
        spotlight *wheel = nullptr;
        u32 signature() const noexcept override { return AUIK_TAG_REFERENCE_IMAGES; }
        void update_layout_min_size_force() override { set_required_size({0.f}); }
        u32 depth_requirement() const override { return 5; }
        AUIK_EXT_GUIZMO_EXPORT style_update_flags update_style() override;
        AUIK_EXT_GUIZMO_EXPORT void update_layout(bool known) override;
        AUIK_EXT_GUIZMO_EXPORT void rebuild_clip_rects() override;
        AUIK_EXT_GUIZMO_EXPORT void reset_draw_records() override;
        AUIK_EXT_GUIZMO_EXPORT void draw(draw_ctx &ctx) override;
        AUIK_EXT_GUIZMO_EXPORT void on_click(mouse_key key, key_press_state state, u32 count) override;
        AUIK_EXT_GUIZMO_EXPORT void on_drag(const amal::vec2 &delta, key_press_state state) override;

    private:
        struct entry : reference_state
        {
            texture_id texture;
            amal::vec2 dimensions;
            amal::rect bounds{};
            reference_quad quad{};
            textured_vertex_stream_vertex corners[4]{};
            bool drawable = false, missing = false;
            bool focused = false;
            amal::rect slot{};
            draw_data_id image{}, frame{};
        };
        void changed();
        void discard(entry &e);
        amal::rect area(const entry &e) const;
        acul::vector<u16> _clips;
        void shift(entry &e, amal::vec2 delta);
        void activate(u32 index, bool reposition);
        template <class T> static auto transform(T &e) -> decltype((e.normal))
        {
            return e.focused ? e.focus_pose : (e.aligned ? e.arranged : e.normal);
        }
        struct edit_snapshot
        {
            u32 index;
            reference_pose pose;
            amal::vec2 offset, shift, relative_center;
            f32 opacity;
        };
        f32 _edit_opacity = 0.f, _edit_scale = 1.f;
        acul::vector<edit_snapshot> _before_edit;
        acul::vector<entry> _images;
        acul::vector<u32> _order;
        acul::vector<vertex_stream_vertex> _vertices;
        acul::vector<u32> _indices;
        void arrange();
        bool _moving = false;
        amal::vec2 _drag_min{}, _drag_max{}, _drag_delta{}, _drag_applied{};
        u32 _wrap_color = 0xccafaaaau;

        void select(u32 index);
        amal::vec4 _margin{0.f};
        reference_layout _saved_layout = reference_layout::free;
        acul::vector<reference_state> _saved_alignment;
        f32 _width = 224.f, _gap = 12.f;
        amal::vec2 _align{0.f};
        u32 _active = 0, _anchor = ~0u;
        reference_layout _mode = reference_layout::free;
    };
} // namespace auik::guizmo
