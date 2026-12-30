#include <auik/auik.hpp>
#include <auik/detail/depth.hpp>
#include <auik/detail/vertex_draw/quads.hpp>
#include <auik/ext/guizmo/spotlight.hpp>
#include <auik/post_effects.hpp>
#include <auik/widgets/image.hpp>
#include <auik/widgets/layout.hpp>
#include <auik/widgets/tooltip.hpp>

namespace auik::guizmo
{
    namespace
    {
        constexpr f32 tau = 2.f * amal::pi<f32>();
        const auto flags = widget_flags::visible | widget_flags::attachable | widget_flags::hittable;
        const auto events = event_flags::click | event_flags::drag;
        inline u32 accent() { return detail::pack_rgba8(255, 190, 49, 255); }
    } // namespace

    spotlight::spotlight(u32 id)
        : widget(id, flags, events | event_flags::hover, {{0.f}, AUIK_SIZE_FILL}, AUIK_TAG_SPOTLIGHT)
    {
    }
    spotlight::~spotlight()
    {
        _return.cancel(this);
        for (auto &b : _buttons)
        {
            if (b.control->attached()) b.control->on_detach();
            b.control->set_parent(nullptr);
            b.control->set_focus_parent(nullptr);
            acul::release(b.control);
        }
    }

    void spotlight::on_attach()
    {
        widget::on_attach();
        for (auto &b : _buttons)
            if (!b.control->attached()) b.control->on_attach();
    }

    void spotlight::on_detach()
    {
        for (auto &b : _buttons)
            if (b.control->attached()) b.control->on_detach();
        widget::on_detach();
    }

    void spotlight::invalidate_style()
    {
        widget::invalidate_style();
        for (auto &b : _buttons) b.control->invalidate_style();
    }

    void spotlight::add_state_flags_inherit(widget_state_flags state)
    {
        widget::add_state_flags_inherit(state);
        if (!visible()) state &= ~widget_state_flags::visible;
        for (auto &b : _buttons) b.control->add_state_flags_inherit(state);
    }

    void spotlight::remove_state_flags_inherit(widget_state_flags state)
    {
        widget::remove_state_flags_inherit(state);
        for (auto &b : _buttons) b.control->remove_state_flags_inherit(state);
    }

    void spotlight::translate(const amal::vec2 &delta)
    {
        widget::translate(delta);
        for (auto &b : _buttons) b.control->translate(delta);
    }

    void spotlight::reset_clip_rect_records()
    {
        widget::reset_clip_rect_records();
        for (auto &b : _buttons) b.control->reset_clip_rect_records();
    }

    void spotlight::rebuild_clip_rects()
    {
        if (parent()) set_clip_id(parent()->content_clip_id());
        for (auto &b : _buttons)
        {
            b.control->set_clip_id(clip_id());
            b.control->rebuild_clip_rects();
        }
    }

    u32 spotlight::depth_requirement() const
    {
        u32 slots = 1u;
        for (const auto &b : _buttons) slots += b.control->depth_requirement();
        return slots;
    }

    void spotlight::update_depth(const amal::vec2 &range)
    {
        widget::update_depth(range);
        detail::depth_cursor cursor(depth_range(), depth_requirement());
        cursor.next();
        for (auto &b : _buttons) b.control->update_depth(cursor.next(b.control->depth_requirement()));
    }

    void spotlight::back_hit_depth()
    {
        widget::back_hit_depth();
        for (auto &b : _buttons) b.control->back_hit_depth();
    }

    void spotlight::restore_hit_depth()
    {
        widget::restore_hit_depth();
        for (auto &b : _buttons) b.control->restore_hit_depth();
    }

    void spotlight::return_to_rest()
    {
        if (_angle == 0.f) return;
        _return.duration = .18;
        _return.from = _angle;
        _return.at_start = [](animation_state *, widget *owner, void *, f64 now) {
            static_cast<spotlight *>(owner)->_return_start = now;
        };
        _return.tick = [](animation_state *state, widget *owner, void *, f64 now) {
            auto *wheel = static_cast<spotlight *>(owner);
            const auto t = get_default_animation_progress(wheel->_return_start, state->duration, now);
            wheel->_angle = state->from * (1.f - t);
            detail::get_context().dirty_flags |= dirty_flags::hit_rect_update;
            if (wheel->logically_visible())
            {
                if (t >= 1.f) wheel->_dismissed_tip = wheel->_hover;
                wheel->redraw_external(true);
            }
            return t < 1.f;
        };
        start_animation(_return, this);
    }

    vertex_image_button *spotlight::add_button(u32 id, u32 icon, const char *label, wheel_action action,
                                               acul::unique_function<void(f32)> callback, f32 value, bool enabled)
    {
        auto *control = make_vertex_image_button(id, get_cached_image(icon), amal::vec2{20.f * dpi});
        control->set_style_tag(action == wheel_action::toggle && value ? selected_style : button_style);
        control->add_post_effect(get_rotate_post_effect());
        control->bind().on_hover([this](hover_event &e) { on_hover(e.state); });
        control->bind().on_click([this](click_event &e) { on_click(e.key, e.state, e.click_count); });
        control->bind().on_drag([this](drag_event &e) { on_drag(e.delta, e.state); });
        if (action == wheel_action::drag || action == wheel_action::command_drag)
            control->bind().on_drag_cancel([this](element_id origin) {
                if (_drag == ~0u || button_index(origin) != _drag) return false;
                finish_drag(true);
                return true;
            });
        if (!enabled) control->set_disabled();
        _buttons.emplace_back(button{icon, label, action, acul::move(callback), value, control});
        control->set_parent(this);
        control->set_focus_parent(this);
        control->update_style_invalidated();
        invalidate_layout_measure();
        if (attached()) control->on_attach();
        return control;
    }

    u32 spotlight::button_index(element_id target) const
    {
        if (target.widget_id == id()) return target.element_id ? u32(_buttons.size()) : ~0u;
        for (u32 i = 0; i < _buttons.size(); ++i)
            if (_buttons[i].control->id() == target.widget_id) return i;
        return ~0u;
    }

    void spotlight::set_enabled(u32 button_id, bool enabled)
    {
        const auto index = button_index({button_id});
        if (index >= _buttons.size()) return;
        auto *control = _buttons[index].control;
        if (control->disabled() != enabled) return;
        if (enabled) control->unset_disabled();
        else control->set_disabled();
        if (visible() && clip_id() != 0xffffu) control->sync_widget_flags();
    }

    void spotlight::set_value(u32 button_id, f32 value)
    {
        const auto index = button_index({button_id});
        if (index >= _buttons.size()) return;
        auto &b = _buttons[index];
        if (value == b.value) return;
        b.value = value;
        if (b.action != wheel_action::toggle) return;
        b.control->set_style_tag(value ? selected_style : button_style);
        b.control->sync_widget_style();
    }

    style_update_flags spotlight::update_style()
    {
        style_update_flags changes = style_update_flags::none;
        for (auto &b : _buttons) changes |= b.control->update_style_invalidated();
        auto *theme = get_theme();
        if (hub_style)
        {
            const auto &style = theme->get_style(
                theme->get_resolved_style(hub_style, id(), parent() ? parent()->id() : 0u, style_state::normal));
            if (_hub_color != style.border_color())
            {
                _hub_color = style.border_color();
                changes |= style_update_flags::redraw;
            }
        }
        const auto &surface = theme->get_style(
            theme->get_resolved_style(surface_style, id(), parent() ? parent()->id() : 0u, style_state::normal));
        const f32 width = surface.has_visible_border() ? surface.border_thickness() : 0.f;
        if (_surface_color == surface.background_color() && _border_color == surface.border_color() &&
            _border_width == width)
            return changes;
        _surface_color = surface.background_color();
        _border_color = surface.border_color();
        _border_width = width;
        return changes | style_update_flags::redraw;
    }
    void spotlight::move_to(amal::vec2 screen)
    {
        _requested_center = _center = screen - position();
        _placed = true;
        detail::get_context().dirty_flags |= dirty_flags::hit_rect_update;
        redraw_external(true);
    }
    void spotlight::move_by(amal::vec2 delta) { move_to(position() + (_placed ? _requested_center : _center) + delta); }

    void spotlight::update_layout(bool known)
    {
        widget::update_layout(known);
        if (_buttons.empty()) return;
        const f32 nominal = amal::max(78.f, 46.f * _buttons.size() / tau);
        _scale = amal::max(0.f, amal::min(dpi, amal::min(size().x, size().y) / (2.f * (nominal + 31.f))));
        _radius = nominal * _scale;
        for (auto &b : _buttons)
        {
            auto *child = b.control;
            if (child->style_invalidated()) child->update_style_invalidated();
            child->update_layout_min_size_force();
            const auto extent = child->required_size() * (_scale / dpi);
            if (_scale < dpi) child->set_required_size(extent);
            child->set_layout_size(extent);
            child->update_layout(true);
        }
        rebuild_clip_rects();
    }
    void spotlight::reset_draw_records()
    {
        widget::reset_draw_records();
        for (auto &b : _buttons) b.control->reset_draw_records();
        for (auto &hit : _band_hits) hit = {};
        _arc = {};
        _rim = {};
        _hub = {};
        _batch = {};
    }
    void spotlight::draw(draw_ctx &ctx)
    {
        if (_buttons.empty()) return;
        const auto extent = size();
        const f32 step = tau / _buttons.size();
        const f32 scale = _scale, radius = _radius, outer = radius + 22.f * scale;
        if (!_placed && extent.x > 0.f && extent.y > 0.f && logically_visible())
        {
            _requested_center = initial_center ? initial_center() - position() : extent * .5f;
            _placed = true;
        }
        _center = _requested_center;
        const f32 hub = 14.f * scale;
        _center.x = amal::clamp(_center.x, hub, extent.x - hub);
        _center.y = amal::clamp(_center.y, hub, extent.y - hub);
        if (constrain_center) _center = constrain_center(_center, hub);
        const auto center = position() + _center;
        detail::depth_cursor layers(depth_range(), depth_requirement());
        detail::depth_cursor depths(layers.next(), 3);
        const auto rim_depth = detail::next_depth(depths.next());
        const auto surface_depth = detail::next_depth(depths.next());
        const auto z = detail::next_depth(depths.next());
        auto r = rect();
        r.id.element_id = 0;
        auto outline = [&](draw_data_id &id, f32 radius, f32 width, f32 depth, u32 color, bool hit) {
            r.bounds = {center - amal::vec2{radius}, amal::vec2{2.f * radius}};
            r.depth = r.hit_depth = depth;
            quads_instance_data q{};
            q.rect = r.bounds;
            q.z_order = depth;
            q.border_radius = radius;
            q.border_color = color;
            q.border_thickness = width;
            q.mask = clip_id() | (15u << 16u) | ((AUIK_HAS_BORDER_BIT | AUIK_HAS_RADIUS_BIT) << 20u);
            set_quads_border_mask(q, AUIK_BORDER_ALL_BITS);
            emit_context_draw(ctx, get_overlay_quads_stream(), id, &q, r, hit);
        };

        // The overlay stream blends the exposed edges against the reference textures.
        // Its depth keeps it behind the wheel surface and buttons.
        const f32 band = 22.f * scale;
        const f32 width = amal::min(_border_width, band);
        const u32 stroke = width > 0.f ? _border_color : _surface_color;
        outline(_rim, outer + .5f, 2.f * band + .5f, rim_depth, stroke, false);
        const u32 hub_color = _hub_hover ? accent() : _hub_color;
        outline(_hub, hub, amal::max(2.f, 2.f * scale), z,
                (_tip_visible || _hover != ~0u || _drag != ~0u) ? 0u : hub_color, can_emit_hit(ctx));
        _vertices.clear();
        _indices.clear();
        constexpr u32 segments = band_sections * 2;
        // The gaps belong to the ring, below the button hits. Keep the centre open for image interaction.
        r.id.element_id = u32(_buttons.size()) + 1;
        r.hit_depth = surface_depth;
        amal::vec2 last{0.f, -1.f};
        const f32 half = amal::max(0.f, band - width - 1.f);
        for (u32 i = 0; i < segments; ++i)
        {
            const f32 a = tau * i / segments;
            const amal::vec2 dir{amal::sin(a), -amal::cos(a)};
            if (i % 2 == 0 && can_emit_hit(ctx))
            {
                const auto prev =
                    i ? last : amal::vec2{-amal::sin(tau / band_sections), -amal::cos(tau / band_sections)};
                const auto lo = amal::min(prev, dir);
                const auto hi = amal::max(prev, dir);
                const auto begin = lo * radius - amal::abs(lo) * band;
                const auto end = hi * radius + amal::abs(hi) * band;
                r.bounds = {center + begin, end - begin};
                emit_quads_hit_rect_only(ctx, _band_hits[i / 2], r, true);
                last = dir;
            }
            auto sample = [&](f32 offset, u32 color) {
                detail::append_vertex(_vertices, center + dir * (radius + offset), surface_depth, color, clip_id());
            };
            sample(-half - 1.f, stroke);
            sample(-half, _surface_color);
            sample(half, _surface_color);
            sample(half + 1.f, stroke);
            detail::append_aa_strip_indices(_indices, i * 4, ((i + 1) % segments) * 4);
        }
        // Button backgrounds blend over the ring and write depth in the same stream.
        vertex_stream_batch_data batch{_vertices.data(), _indices.data(), u32(_vertices.size()), u32(_indices.size())};
        emit_vertex_stream_batch(ctx, get_primary_vertex_stream(), _batch, batch, rect(), false, false);

        for (u32 i = 0; i < _buttons.size(); ++i)
        {
            auto &b = _buttons[i];
            auto *control = b.control;
            const f32 a = i * step + _angle;
            const auto p = center + amal::vec2{amal::sin(a), -amal::cos(a)} * radius;
            control->translate(p - control->size() * .5f - control->position());
            if (auto *rotation = get_rotate_post_effect_data(control->get_post_effect(), control->get_post_id()))
            {
                rotation->center = p;
                rotation->angle = a;
            }
            control->draw_local(ctx);
        }
        _vertices.clear();
        _indices.clear();
        const bool dragging = _drag < _buttons.size();
        const f32 sweep = dragging ? amal::fmod(_angle, tau) : 0.f;
        const f32 start = dragging ? _drag * step : 0.f;
        const f32 half_width = 1.5f * scale;
        const f32 solid = amal::max(0.f, half_width - .5f);
        const u32 transparent = accent() & 0x00ffffffu;
        const detail::stroke_sample samples[] = {
            {-half_width - .5f, transparent}, {-solid, accent()}, {solid, accent()}, {half_width + .5f, transparent}};
        for (u32 j = 0; j <= segments; ++j)
        {
            const f32 a = start + sweep * j / segments;
            const amal::vec2 dir{amal::sin(a), -amal::cos(a)};
            for (const auto &sample : samples)
                detail::append_vertex(_vertices, center + dir * (outer + 4.f * scale + sample.offset), z, sample.color,
                                      clip_id());
            if (!j) continue;
            const u32 next = 4 * j;
            if (sweep < 0.f) detail::append_aa_strip_indices(_indices, next, next - 4);
            else detail::append_aa_strip_indices(_indices, next - 4, next);
        }
        vertex_stream_batch_data arc{_vertices.data(), _indices.data(), u32(_vertices.size()), u32(_indices.size())};
        emit_vertex_stream_batch(ctx, overlay_stream ? overlay_stream : get_primary_vertex_stream(), _arc, arc, rect(),
                                 false, false);
    }
    void spotlight::on_hover(hover_state state)
    {
        const auto &ctx = detail::get_context();
        const auto current = button_index(ctx.hover_id);
        // AUIK sends leave/enter even when only the element within this wheel changes.
        if (state == hover_state::leave && current != ~0u && current != _hover) return;
        _hub_hover = state == hover_state::enter && ctx.hover_id.widget_id == id() && ctx.hover_id.element_id == 0;
        _hover = state == hover_state::leave ? ~0u : current;
        if (current != _dismissed_tip) _dismissed_tip = ~0u;
        if (_pressed != ~0u || _drag != ~0u) return;
        // Keep the last label in the gaps, without highlighting or activating the old button.
        if (_hover != _buttons.size()) update_tip();
        redraw_external(true);
    }
    void spotlight::dismiss_tip()
    {
        _tip_visible = false;
        hide_popup_tip(this);
    }
    void spotlight::update_tip()
    {
        popup_tip_settings settings{
            .position = [this](const amal::vec2 &extent, const amal::vec4 &) {
                return position() + _center - extent * .5f;
            },
            .delay = 0.,
            .style_tag = tip_style};
        const u32 index = _drag < _buttons.size() ? _drag : _pressed;
        if (index < _buttons.size() &&
            (_buttons[index].action == wheel_action::drag || _buttons[index].action == wheel_action::command_drag) &&
            drag_tip)
            update_popup_tip(this, drag_tip(_buttons[index].icon), acul::move(settings));
        else if (_hover < _buttons.size() && _hover != _dismissed_tip && _pressed == ~0u && !_return.active())
            update_popup_tip(this, tr(_buttons[_hover].label), acul::move(settings));
        else return dismiss_tip();
        _tip_visible = true;
    }
    void spotlight::on_click(mouse_key key, key_press_state state, u32)
    {
        if (key == mouse_key::middle && state == key_press_state::release && !detail::get_io().drag_id && middle_click)
            middle_click();
        const auto hover = detail::get_context().hover_id;
        const u32 i = button_index(hover);
        if (key != mouse_key::left) return;
        _dismissed_tip = i;
        if (state == key_press_state::press)
        {
            _return.cancel(this);
            if (i < _buttons.size()) focus_widget(this);
            _pressed = i < _buttons.size() && !_buttons[i].control->disabled() ? i : ~0u;
            update_tip();
            redraw_external(true);
            return;
        }
        if (state != key_press_state::release) return;
        if (_drag != ~0u) return;
        dismiss_tip();
        return_to_rest();
        const u32 pressed = _pressed;
        _pressed = ~0u;
        if (i == pressed && i < _buttons.size() && _buttons[i].action != wheel_action::drag)
        {
            auto &b = _buttons[i];
            if (b.action == wheel_action::toggle) set_value(b.control->id(), b.value ? 0.f : 1.f);
            if (b.callback) b.callback(b.value);
        }
        redraw_external(true);
    }
    void spotlight::finish_drag(bool cancelled)
    {
        const bool editing = _drag != ~0u;
        _pressed = _drag = ~0u;
        dismiss_tip();
        if (editing && end_drag) end_drag(cancelled);
        return_to_rest();
        redraw_external(true);
    }

    void spotlight::on_drag(const amal::vec2 &delta, key_press_state state)
    {
        if (detail::get_io().drag_key_flags & mouse_key::middle) return;
        const auto id = detail::get_context().io.drag_id;

        if (state == key_press_state::release)
        {
            finish_drag(false);
            return;
        }
        else if (id.widget_id == this->id() && id.element_id == 0)
        {
            move_by(delta);
            return;
        }
        else if (const u32 index = button_index(id); index < _buttons.size())
        {
            auto &b = _buttons[index];
            if (b.control->disabled() || (b.action != wheel_action::drag && b.action != wheel_action::command_drag))
                return;
            if (_drag != index)
            {
                _return.cancel(this);
                _start_angle = _raw_angle = _angle;
                if (begin_drag) begin_drag();
            }
            _drag = index;
            // Screen Y increases downwards, so positive angular motion is clockwise.
            const auto current = get_mouse_pos() - position() - _center;
            const auto previous = current - delta;
            const f32 hub = 14.f * _scale;
            if (amal::dot(current, current) < hub * hub || amal::dot(previous, previous) < hub * hub) return;
            const f32 cross = previous.x * current.y - previous.y * current.x;
            _raw_angle += amal::atan2(cross, amal::dot(previous, current));
            constexpr f32 snap = tau / 72.f;
            const f32 next =
                (detail::get_io().active_mods & key_mode::shift) ? amal::round(_raw_angle / snap) * snap : _raw_angle;
            const f32 turns = (next - _angle) / tau;
            _angle = next;
            detail::get_context().dirty_flags |= dirty_flags::hit_rect_update;
            if (turns && b.callback) b.callback(turns);
            update_tip();
        }
        redraw_external(true);
    }
} // namespace auik::guizmo
