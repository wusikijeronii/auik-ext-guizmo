#pragma once

#include <acul/array.hpp>
#include <acul/optional.hpp>
#include "manipulator.hpp"

namespace auik::guizmo
{
    enum class operation
    {
        move,
        rotate,
        scale
    };

    struct axis_manipulator_options
    {
        enum operation operation = operation::move;
        // disabled axes remain visible. the creation flags control which axes exist.
        manipulator_create_flags enabled_axes = manipulator_create_flags::all_axes;
        manipulator_create_flags reversed_handles = manipulator_create_flags::none;
        amal::vec3 view_direction{}; // from the camera toward the pivot, or parallel view direction.
    };

    class AUIK_EXT_GUIZMO_EXPORT axis_manipulator final : public detail::manipulator_widget
    {
    public:
        explicit axis_manipulator(u32 id, manipulator_create_flags flags = manipulator_create_flags::all_axes);
        // the camera matrix maps world coordinates to homogeneous clip coordinates.
        bool project(const amal::mat4 &matrix, const amal::vec3 &pivot, const amal::rect &viewport,
                     const amal::rect &clip_bounds, const axis_manipulator_options &options);
        u32 begin_drag(const amal::vec2 &screen, bool drag_background = false);
        // absolute from press: world translation, rotation in degrees, or scale factors.
        bool drag_delta(const amal::vec2 &screen, amal::vec3 &result);
        bool drag_delta(const amal::vec2 &screen, amal::vec3 &result, bool snap_rotation);
        void end_drag();
        enum operation operation() const { return _frame.operation; }
        // returns the available handle, including both bits for a plane, or edge_handle.
        // begin_drag returns only the axes the drag can change.
        static constexpr u32 edge_handle = 8;
        // the view ring reports its rotation angle in result.z.
        static constexpr u32 view_ring_handle = 16;
        void set_hover(u32 handle);
        u32 pick(const amal::vec2 &screen) const;
        style_update_flags update_style() override;
        u32 signature() const noexcept override { return 0x8be55c13u; }

    private:
        struct palette
        {
            u32 normal = 0u, hover = 0u, active = 0u;
            bool operator==(const palette &) const = default;
        };

        struct plane_size
        {
            f32 width = 0.f, rounding = 0.f, border_width = 0.f;
            bool operator==(const plane_size &) const = default;
        };

        struct plane_appearance
        {
            plane_size size{};
            palette fill{}, border{};
            bool operator==(const plane_appearance &) const = default;
        };

        struct appearance
        {
            f32 reach = 0.f, hover_reach = 0.f;
            f32 shaft_width = 0.f, hover_shaft_width = 0.f;
            amal::vec2 arrow_size{}, hover_arrow_size{};
            acul::array<plane_appearance, 3> planes{};
            plane_appearance locked_plane{};
            acul::array<palette, 3> axes{};
            u32 locked_alpha = 0xff000000u;
            u32 dimmed_alpha = 255u, hover_dimmed_alpha = 255u;
            f32 guide_width = 0.f, drag_pivot_diameter = 0.f;
            acul::array<u32, 3> guide_colors{};
            f32 rotation_radius = 0.f, rotation_width = 0.f, hover_rotation_width = 0.f;
            f32 view_ring_gap = 0.f, view_ring_width = 0.f, view_ring_outline_width = 0.f;
            u32 view_ring_outline_color = 0u;
            acul::array<u32, 3> rotation_sector_colors{};
            u32 view_sector_color = 0u;
            palette view_ring{};
            f32 scale_size = 0.f, hover_scale_size = 0.f;
            bool hover_shaft_geometry = false, hover_arrow_geometry = false;
            bool hover_rotation_geometry = false, hover_scale_geometry = false;
            amal::vec2 edge_size{};
            f32 edge_padding = 0.f, edge_rounding = 0.f;
            palette edge{};
            bool operator==(const appearance &) const = default;
        };

        struct frame
        {
            enum operation operation = operation::move;
            acul::array<amal::vec2, 3> axes{}; // projected world axes in logical pixels
            u32 available = 7u;
            u32 enabled = 7u;
            u32 reversed_handles = 0u;
            struct appearance appearance;
            u32 guides = 0;
            amal::vec3 view_direction{};
            f32 guide_length = 0;
            u32 rotation_handle = 0u;
            f32 rotation_start = 0.f, rotation_sweep = 0.f;
            amal::vec2 edge_direction{};
            bool operator==(const frame &) const = default;
        };

        struct segment
        {
            amal::vec2 a, b;
            f32 width;
            palette color;
            u32 handle;
        };
        struct triangle
        {
            amal::vec2 a, b, c;
            palette color;
            u32 handle;
            u32 fringe_mask = 0u;
        };
        struct projection
        {
            amal::mat4 matrix;
            amal::vec3 pivot;
            amal::rect viewport, bounds;
            axis_manipulator_options options;
        };
        manipulator_create_flags _create_flags;
        acul::optional<projection> _projection;
        acul::optional<appearance> _appearance;
        frame _frame, _drag_frame;
        appearance read_appearance() const;
        bool project_frame(const projection &projection, bool visual_changed = false);
        f32 _world_radius = 1.f, _drag_world_radius = 1.f;
        amal::vec2 _start{}, _center{};
        u32 _drag_mask = 0, _drag_handle = 0, _hover = 0;
        bool _dragging = false;
        f32 _rotation_input = 0.f, _rotation_angle = 0.f;
        f32 _rotation_start = 0.f, _rotation_sweep = 0.f;
        static acul::array<amal::vec2, 2> rotation_axes(const frame &frame, u32 handle);
        void place(const amal::vec2 &pivot, const frame &frame, bool visual_changed);
        struct geometry
        {
            acul::vector<segment> segments;
            acul::vector<triangle> faces;
        };
        geometry _hit_geometry, _hover_geometry;
        u32 _hover_geometry_mask = 0u;
        bool has_view_ring() const;
        u32 hit_handle(const amal::vec2 &screen) const;
        void rebuild_cached_visuals();
        void build_geometry(geometry &geometry, u32 hover = 0u) const;
    };
} // namespace auik::guizmo
