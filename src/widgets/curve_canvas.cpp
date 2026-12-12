#include <auik/auik.hpp>
#include <auik/ext/guizmo/curve_canvas.hpp>

namespace auik::guizmo
{
    curve_canvas::curve_canvas(u32 id, class grid *grid, class curve *curve, curve_canvas_flags canvas_flags,
                               const amal::vec2 &inline_size, struct widget_flags widget_flags)
        : block(id, widget_flags, AUIK_TAG_GUIZMO_CURVE_CANVAS),
          _grid(grid),
          _curve(curve),
          _rubber_band(acul::alloc<class rubber_band>(id, widget_flags::visible)),
          _canvas_flags(canvas_flags)
    {
        set_size(inline_size);
        add_event_flags(event_flags::click | event_flags::drag);
        if (_grid) add_child_to_background(_grid);
        if (_curve)
        {
            if (_grid) _grid->set_view(_curve->view());
            _curve->set_bounds_hit_enabled(false);
            add_child(_curve);
        }
        add_child_to_foreground(_rubber_band);
        reset_clamp_to_view();
    }

    control_curve *curve_canvas::control_curve() const
    {
        return _curve && _curve->signature() == AUIK_TAG_GUIZMO_CONTROL_CURVE
                   ? static_cast<class control_curve *>(_curve)
                   : nullptr;
    }

    void curve_canvas::set_rubber_band_enabled(bool enabled)
    {
        if (enabled == rubber_band_enabled()) return;
        if (enabled) _canvas_flags |= curve_canvas_flags::rubber_band;
        else
        {
            _canvas_flags &= ~curve_canvas_flags::rubber_band;
            if (_rubber_band->active()) _rubber_band->dispatch_drag({}, key_press_state::release);
            _rubber_band->set_visible();
            _rubber_band->clear_commit();
        }
    }

    void curve_canvas::set_clamp(const amal::vec2 &minimum, const amal::vec2 &maximum)
    {
        if (auto *controls = control_curve()) controls->set_clamp(minimum, maximum);
    }

    void curve_canvas::clear_clamp()
    {
        if (auto *controls = control_curve()) controls->clear_clamp();
    }

    void curve_canvas::reset_clamp_to_view()
    {
        if (!_curve) return;
        set_clamp(_curve->view().offset, _curve->view().offset + _curve->view().size);
    }

    void curve_canvas::rebuild_clip_rects()
    {
        block::rebuild_clip_rects();
        invalidate_hit_rect(_hit_draw);
    }

    void curve_canvas::reset_draw_records()
    {
        block::reset_draw_records();
        _hit_draw = {};
    }

    void curve_canvas::draw(draw_ctx &ctx)
    {
        quads_instance_data hidden{};
        emit_quads_instance(ctx, get_primary_quads_stream(), _hit_draw, hidden, rect(), false, can_emit_hit(ctx));
        block::draw(ctx);
    }

    void curve_canvas::on_click(mouse_key key, key_press_state state, u32 click_count)
    {
        (void)click_count;
        if (key != mouse_key::left || state != key_press_state::press) return;
        const element_id target = detail::get_context().hover_id;
        if (target.widget_id != id() || target.tag_id != AUIK_TAG_GUIZMO_CURVE_CANVAS) return;
        _selection_mods = active_key_mods();
        if ((_selection_mods & key_mode::shift) && control_curve() &&
            control_curve()->insert_point_at(get_mouse_pos(), true))
            return;
        if (auto *controls = control_curve(); controls && !(_selection_mods & (key_mode::control | key_mode::alt)))
            controls->clear_selection();
    }

    void curve_canvas::on_drag(const amal::vec2 &delta, key_press_state state)
    {
        const element_id drag_id = detail::get_context().io.drag_id;
        if (!rubber_band_enabled() || drag_id.widget_id != id() || drag_id.tag_id != AUIK_TAG_GUIZMO_CURVE_CANVAS)
            return;
        _rubber_band->dispatch_drag(delta, state);
        if (state == key_press_state::release)
        {
            // rubber_band hides itself after committing. curve_canvas keeps the inactive overlay in its
            // foreground layer so it retains a valid layout and depth for the next drag.
            _rubber_band->set_visible();
            commit_rubber_band();
        }
    }

    void curve_canvas::commit_rubber_band()
    {
        if (!_rubber_band->committed()) return;
        auto *controls = control_curve();
        if (!controls)
        {
            _rubber_band->clear_commit();
            return;
        }

        const amal::rect selection = _rubber_band->selection_rect();
        acul::vector<size_t> matches;
        matches.reserve(controls->bezier_curve().points.size());
        for (size_t point_index = 0u; point_index < controls->bezier_curve().points.size(); ++point_index)
        {
            const amal::vec2 point = controls->map_to_screen(controls->bezier_curve().points[point_index].position);
            if (point.x >= amal::get_rect_left(selection) && point.x <= amal::get_rect_right(selection) &&
                point.y >= amal::get_rect_top(selection) && point.y <= amal::get_rect_bottom(selection))
                matches.push_back(point_index);
        }

        if (_selection_mods & key_mode::alt)
            for (size_t point_index : matches) controls->deselect_point(point_index);
        else if (_selection_mods & key_mode::control)
            for (size_t point_index : matches) controls->select_point(point_index, true);
        else controls->set_selected_points(matches);
        _rubber_band->clear_commit();
    }
} // namespace auik::guizmo
