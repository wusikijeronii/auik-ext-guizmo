#pragma once
#include <acul/functional/unique_function.hpp>
#include <amal/trigonometric.hpp>
#include <auik-ext-guizmo/symbol_export.h>
#include <auik/animation.hpp>
#include <auik/pipelines.hpp>
#include <auik/widgets/image_button.hpp>
#include <auik/widgets/widget.hpp>


#define AUIK_TAG_SPOTLIGHT 0x2372D5C3u

namespace auik::guizmo
{
    enum class wheel_action : u8
    {
        command,
        toggle,
        drag,
        command_drag
    };

    class spotlight final : public auik::widget
    {
    public:
        AUIK_EXT_GUIZMO_EXPORT explicit spotlight(u32 id);
        AUIK_EXT_GUIZMO_EXPORT ~spotlight() override;
        f32 drag_turns() const { return (_angle - _start_angle) / (2.f * amal::pi<f32>()); }
        // Drag callbacks receive signed increments in turns, independent of the parameter range.
        AUIK_EXT_GUIZMO_EXPORT vertex_image_button *add_button(u32 id, u32 icon, const char *label, wheel_action action,
                                                               acul::unique_function<void(f32)> callback,
                                                               f32 value = 0.f, bool enabled = true);
        AUIK_EXT_GUIZMO_EXPORT void move_to(amal::vec2 screen);
        AUIK_EXT_GUIZMO_EXPORT void dismiss_tip();
        AUIK_EXT_GUIZMO_EXPORT void move_by(amal::vec2 delta);
        acul::unique_function<amal::vec2()> initial_center;
        acul::unique_function<amal::vec2(amal::vec2, f32)> constrain_center;
        acul::unique_function<acul::string(u32)> drag_tip;
        acul::unique_function<void()> begin_drag;
        acul::unique_function<void(bool cancelled)> end_drag;
        acul::unique_function<void()> middle_click;
        u32 hub_style = 0;
        draw_stream *overlay_stream = nullptr;
        u32 tip_style = 0, surface_style = 0, button_style = 0, selected_style = 0;
        AUIK_EXT_GUIZMO_EXPORT void set_value(u32 button_id, f32 value);
        AUIK_EXT_GUIZMO_EXPORT void set_enabled(u32 button_id, bool enabled);
        f32 dpi = 1.f;
        u32 signature() const noexcept override { return AUIK_TAG_SPOTLIGHT; }
        void update_layout_min_size_force() override { set_required_size({0.f}); }
        AUIK_EXT_GUIZMO_EXPORT style_update_flags update_style() override;
        AUIK_EXT_GUIZMO_EXPORT void update_layout(bool known) override;
        AUIK_EXT_GUIZMO_EXPORT void on_attach() override;
        AUIK_EXT_GUIZMO_EXPORT void on_detach() override;
        AUIK_EXT_GUIZMO_EXPORT void invalidate_style() override;
        AUIK_EXT_GUIZMO_EXPORT void add_state_flags_inherit(widget_state_flags flags) override;
        AUIK_EXT_GUIZMO_EXPORT void remove_state_flags_inherit(widget_state_flags flags) override;
        AUIK_EXT_GUIZMO_EXPORT void translate(const amal::vec2 &delta) override;
        AUIK_EXT_GUIZMO_EXPORT void reset_clip_rect_records() override;
        AUIK_EXT_GUIZMO_EXPORT void rebuild_clip_rects() override;
        AUIK_EXT_GUIZMO_EXPORT u32 depth_requirement() const override;
        AUIK_EXT_GUIZMO_EXPORT void update_depth(const amal::vec2 &range) override;
        AUIK_EXT_GUIZMO_EXPORT void back_hit_depth() override;
        AUIK_EXT_GUIZMO_EXPORT void restore_hit_depth() override;
        AUIK_EXT_GUIZMO_EXPORT void reset_draw_records() override;
        AUIK_EXT_GUIZMO_EXPORT void draw(draw_ctx &ctx) override;
        AUIK_EXT_GUIZMO_EXPORT void on_hover(hover_state state) override;
        AUIK_EXT_GUIZMO_EXPORT void on_click(mouse_key key, key_press_state state, u32 count) override;
        AUIK_EXT_GUIZMO_EXPORT void on_drag(const amal::vec2 &delta, key_press_state state) override;

    private:
        struct button
        {
            u32 icon;
            const char *label;
            wheel_action action;
            acul::unique_function<void(f32)> callback;
            f32 value;
            vertex_image_button *control;
        };
        acul::vector<button> _buttons;
        acul::vector<vertex_stream_vertex> _vertices;
        acul::vector<u32> _indices;
        static constexpr u32 band_sections = 64;
        draw_data_id _band_hits[band_sections]{};
        draw_data_id _rim{}, _hub{}, _batch{}, _arc{};
        amal::vec2 _center{0.f}, _requested_center{0.f};
        bool _placed = false, _hub_hover = false, _tip_visible = false;
        u32 _surface_color = 0, _border_color = 0;
        u32 _hub_color = auik::detail::pack_rgba8(155, 155, 158, 255);
        f32 _border_width = 0.f;
        f32 _scale = 1.f, _radius = 0.f;
        u32 button_index(element_id target) const;
        void finish_drag(bool cancelled);
        u32 _pressed = ~0u, _dismissed_tip = ~0u;
        u32 _hover = ~0u, _drag = ~0u;
        f32 _angle = 0.f, _raw_angle = 0.f, _start_angle = 0.f;
        animation_state _return;
        f64 _return_start = 0;
        void return_to_rest();
        void update_tip();
    };
} // namespace auik::guizmo
