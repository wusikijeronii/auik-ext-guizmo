#pragma once

#include <acul/optional.hpp>
#include "manipulator.hpp"

namespace auik::guizmo
{
    enum class control_line_visibility
    {
        always,
        during_drag
    };

    struct control_manipulator_options
    {
        acul::optional<amal::vec3> line_anchor; // same coordinate space as the control position.
        control_line_visibility line_visibility = control_line_visibility::always;
    };

    class AUIK_EXT_GUIZMO_EXPORT control_manipulator final : public detail::manipulator_widget
    {
    public:
        // choose exactly one of the shared axis flags to constrain the drag.
        control_manipulator(u32 id, manipulator_create_flags flags);
        bool project(const amal::mat4 &matrix, const amal::vec3 &point, const amal::rect &viewport,
                     const amal::rect &bounds, const control_manipulator_options &options = {});
        bool pick(amal::vec2 screen) const;
        void set_hover(bool hovered);
        bool begin_drag(amal::vec2 screen);
        // displacement from press in control coordinates, measured along the chosen axis.
        bool drag_delta(amal::vec2 screen, f32 &delta);
        void end_drag();
        style_update_flags update_style() override;
        u32 signature() const noexcept override { return 0x74a56c92u; }

    private:
        const u32 _axis_mask;
        amal::vec2 _projected_axis{}, _press{}, _drag_axis{};
        acul::optional<amal::vec2> _anchor;
        control_line_visibility _line_visibility = control_line_visibility::always;
        f32 _diameter = 0.f, _line_width = 0.f;
        u32 _color = 0u, _hover_color = 0u, _active_color = 0u, _line_color = 0u;
        bool _hovered = false, _pressed = false, _dragging = false;

        void rebuild_geometry();
    };
} // namespace auik::guizmo
