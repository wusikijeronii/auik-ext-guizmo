#pragma once

#include <acul/utility.hpp>
#include <acul/vector.hpp>
#include <amal/bezier.hpp>
#include <auik-ext-guizmo/symbol_export.h>
#include <auik/ext/guizmo/widget_tags.hpp>
#include <auik/model.hpp>
#include <auik/pipelines.hpp>
#include <auik/widgets/widget.hpp>

#define AUIK_TAG_GUIZMO_CURVE         0x1BD91815u
#define AUIK_TAG_GUIZMO_CONTROL_CURVE 0x0F24728Eu
#define AUIK_TAG_GUIZMO_CURVE_POINT   0x258A7FD4u
#define AUIK_TAG_GUIZMO_HANDLE_IN     0x9F1C839Eu
#define AUIK_TAG_GUIZMO_HANDLE_OUT    0xFC4EF7C8u

namespace auik::guizmo
{
    class curve : public widget
    {
    public:
        AUIK_EXT_GUIZMO_EXPORT curve(u32 id, const amal::bezier_curve2 &curve = {},
                                     const amal::vec2 &inline_size = AUIK_SIZE_INHERIT,
                                     struct widget_flags widget_flags = get_default_widget_flags(),
                                     u32 style_tag = AUIK_STYLE_TAG_GUIZMO_CURVE,
                                     u32 line_style_tag = AUIK_STYLE_TAG_GUIZMO_CURVE_LINE);
        AUIK_EXT_GUIZMO_EXPORT ~curve() override;

        const amal::bezier_curve2 &bezier_curve() const { return _curve; }
        amal::bezier_curve2 &bezier_curve() { return _curve; }
        const amal::rect &view() const { return _view; }
        f32 flatten_tolerance() const { return _flatten_tolerance; }
        u32 style_tag() const { return _style.tag_id; }
        u32 line_style_tag() const { return _line_style.tag_id; }
        struct model_binding *model_binding() const { return _model_binding; }
        bool bounds_hit_enabled() const { return _bounds_hit_enabled; }
        AUIK_EXT_GUIZMO_EXPORT amal::vec2 map_to_screen(const amal::vec2 &point) const;
        AUIK_EXT_GUIZMO_EXPORT amal::vec2 map_to_curve(const amal::vec2 &point) const;

        AUIK_EXT_GUIZMO_EXPORT void set_curve(const amal::bezier_curve2 &curve);
        AUIK_EXT_GUIZMO_EXPORT void invalidate_curve();
        AUIK_EXT_GUIZMO_EXPORT void set_view(const amal::rect &view);
        AUIK_EXT_GUIZMO_EXPORT void set_flatten_tolerance(f32 tolerance);
        AUIK_EXT_GUIZMO_EXPORT void set_style_tags(u32 style_tag, u32 line_style_tag);
        AUIK_EXT_GUIZMO_EXPORT void set_model_binding(struct model_binding *binding);
        void set_bounds_hit_enabled(bool enabled) { _bounds_hit_enabled = enabled; }

        AUIK_EXT_GUIZMO_EXPORT style_update_flags update_style() override;
        AUIK_EXT_GUIZMO_EXPORT void update_layout_min_size_force() override;
        AUIK_EXT_GUIZMO_EXPORT void update_layout(bool min_size_known) override;
        AUIK_EXT_GUIZMO_EXPORT void translate(const amal::vec2 &delta) override;
        AUIK_EXT_GUIZMO_EXPORT void rebuild_clip_rects() override;
        AUIK_EXT_GUIZMO_EXPORT void reset_draw_records() override;
        u32 depth_requirement() const override { return 1u; }
        AUIK_EXT_GUIZMO_EXPORT void update_depth(const amal::vec2 &depth_range) override;
        AUIK_EXT_GUIZMO_EXPORT void draw(draw_ctx &ctx) override;
        u32 signature() const noexcept override { return AUIK_TAG_GUIZMO_CURVE; }

    protected:
        AUIK_EXT_GUIZMO_EXPORT amal::vec2 curve_to_screen(const amal::vec2 &point) const;
        AUIK_EXT_GUIZMO_EXPORT amal::vec2 screen_to_curve(const amal::vec2 &point) const;
        AUIK_EXT_GUIZMO_EXPORT void invalidate_geometry();
        AUIK_EXT_GUIZMO_EXPORT virtual void rebuild_geometry();
        AUIK_EXT_GUIZMO_EXPORT virtual void draw_controls(draw_ctx &ctx);
        virtual amal::vec2 display_curve_point(const amal::vec2 &point) const { return point; }
        virtual amal::vec2 inset_curve_screen_point(const amal::vec2 &point, f32 inset) const
        {
            (void)inset;
            return point;
        }
        AUIK_EXT_GUIZMO_EXPORT void sync_model_binding();

        amal::bezier_curve2 _curve;
        amal::rect _view{{0.0f, 0.0f}, {1.0f, 1.0f}};
        style_selector _style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CURVE};
        style_selector _line_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CURVE_LINE};
        draw_data_id _curve_draw{};
        acul::vector<vertex_stream_vertex> _curve_vertices;
        acul::vector<vertex_stream_index> _curve_indices;
        acul::vector<amal::vec2> _flattened_points;
        acul::vector<amal::vec2> _screen_points;
        amal::bezier_flatten_workspace2 _flatten_workspace;
        vertex_stream_batch_data _curve_batch{};
        amal::vec2 _curve_depth_range{0.0f, 1.0f};
        u32 _curve_vertex_bucket = 0u;
        u32 _curve_index_bucket = 0u;
        f32 _flatten_tolerance = 0.5f;
        struct model_binding *_model_binding = nullptr;
        bool _geometry_dirty = true;
        bool _curve_offset_dirty = false;
        bool _bounds_hit_enabled = true;
        bool _syncing_model = false;
    };

    class control_curve final : public curve
    {
    public:
        AUIK_EXT_GUIZMO_EXPORT
        control_curve(u32 id, const amal::bezier_curve2 &curve = {}, const amal::vec2 &inline_size = AUIK_SIZE_INHERIT,
                      struct widget_flags widget_flags = get_default_widget_flags() | widget_flags::hittable,
                      u32 style_tag = AUIK_STYLE_TAG_GUIZMO_CURVE,
                      u32 line_style_tag = AUIK_STYLE_TAG_GUIZMO_CURVE_LINE,
                      u32 control_line_style_tag = AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_LINE,
                      u32 point_style_tag = AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_POINT,
                      u32 handle_style_tag = AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_HANDLE);

        AUIK_EXT_GUIZMO_EXPORT void set_control_style_tags(u32 line_style_tag, u32 point_style_tag,
                                                           u32 handle_style_tag);
        const acul::vector<size_t> &selected_points() const { return _selected_points; }
        AUIK_EXT_GUIZMO_EXPORT bool is_point_selected(size_t point_index) const;
        AUIK_EXT_GUIZMO_EXPORT void select_point(size_t point_index, bool additive = false);
        AUIK_EXT_GUIZMO_EXPORT void deselect_point(size_t point_index);
        AUIK_EXT_GUIZMO_EXPORT void set_selected_points(const acul::vector<size_t> &point_indices);
        AUIK_EXT_GUIZMO_EXPORT void clear_selection();
        bool has_clamp() const { return _clamp_enabled; }
        const amal::vec2 &clamp_min() const { return _clamp_min; }
        const amal::vec2 &clamp_max() const { return _clamp_max; }
        AUIK_EXT_GUIZMO_EXPORT void set_clamp(const amal::vec2 &minimum, const amal::vec2 &maximum);
        AUIK_EXT_GUIZMO_EXPORT void clear_clamp();
        AUIK_EXT_GUIZMO_EXPORT bool insert_point_at(const amal::vec2 &screen_position, bool automatic = true);
        AUIK_EXT_GUIZMO_EXPORT style_update_flags update_style() override;
        AUIK_EXT_GUIZMO_EXPORT void reset_draw_records() override;
        u32 depth_requirement() const override { return 3u; }
        AUIK_EXT_GUIZMO_EXPORT void update_depth(const amal::vec2 &depth_range) override;
        AUIK_EXT_GUIZMO_EXPORT void translate(const amal::vec2 &delta) override;
        AUIK_EXT_GUIZMO_EXPORT void on_hover(hover_state state) override;
        AUIK_EXT_GUIZMO_EXPORT void on_click(mouse_key key, key_press_state state, u32 click_count) override;
        AUIK_EXT_GUIZMO_EXPORT void on_drag(const amal::vec2 &delta, key_press_state state) override;
        u32 signature() const noexcept override { return AUIK_TAG_GUIZMO_CONTROL_CURVE; }

    protected:
        AUIK_EXT_GUIZMO_EXPORT void rebuild_geometry() override;
        AUIK_EXT_GUIZMO_EXPORT void draw_controls(draw_ctx &ctx) override;
        AUIK_EXT_GUIZMO_EXPORT amal::vec2 display_curve_point(const amal::vec2 &point) const override;
        AUIK_EXT_GUIZMO_EXPORT amal::vec2 inset_curve_screen_point(const amal::vec2 &point, f32 inset) const override;

    private:
        enum class control_kind : u8
        {
            point,
            handle_in,
            handle_out
        };

        style_selector _control_line_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_LINE};
        style_selector _point_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_POINT};
        style_selector _point_hover_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_POINT};
        style_selector _point_active_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_POINT};
        style_selector _handle_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_HANDLE};
        style_selector _handle_hover_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_HANDLE};
        style_selector _handle_active_style{theme::STYLE_ID_INVALID, AUIK_STYLE_TAG_GUIZMO_CONTROL_CURVE_HANDLE};
        acul::vector<quads_instance_data> _controls;
        acul::vector<draw_data_id> _control_draws;
        acul::vector<detail::rect_data> _control_rects;
        acul::vector<draw_data_id> _control_hits;
        acul::vector<size_t> _selected_points;
        amal::vec2 _control_lines_depth_range{0.0f, 1.0f};
        amal::vec2 _control_points_depth_range{0.0f, 1.0f};
        amal::vec2 _clamp_min{0.0f, 0.0f};
        amal::vec2 _clamp_max{1.0f, 1.0f};
        bool _drag_changed = false;
        bool _clamp_enabled = false;

        void invalidate_controls(bool notify_change = false);
        void sync_control_hits(draw_ctx &ctx);
    };

    inline curve *make_curve(u32 id, const amal::bezier_curve2 &curve = {},
                             const amal::vec2 &inline_size = AUIK_SIZE_INHERIT)
    {
        return acul::alloc<class curve>(id, acul::move(curve), inline_size);
    }

    inline control_curve *make_control_curve(u32 id, const amal::bezier_curve2 &curve = {},
                                             const amal::vec2 &inline_size = AUIK_SIZE_INHERIT)
    {
        return acul::alloc<control_curve>(id, acul::move(curve), inline_size);
    }
} // namespace auik::guizmo
