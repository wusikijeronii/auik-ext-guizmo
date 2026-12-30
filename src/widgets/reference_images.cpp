#include <auik/auik.hpp>
#include <auik/detail/depth.hpp>
#include <auik/detail/vertex_draw/quads.hpp>
#include <auik/ext/guizmo/reference_images.hpp>
#include <auik/ext/guizmo/spotlight.hpp>
#include <auik/widgets/layout.hpp>

namespace auik::guizmo
{
    namespace
    {
        constexpr f32 tau = 2.f * amal::pi<f32>();
        const auto flags = widget_flags::visible | widget_flags::attachable | widget_flags::hittable;
        const auto events = event_flags::click | event_flags::drag;
        inline u32 accent() { return detail::pack_rgba8(255, 190, 49, 255); }
    } // namespace

    reference_images::reference_images(u32 id)
        : widget(id, flags, events, {{0.f}, AUIK_SIZE_FILL}, AUIK_TAG_REFERENCE_IMAGES)
    {
    }
    namespace
    {
        struct reference_change
        {
            reference_images &images;
            explicit reference_change(reference_images &images) : images(images)
            {
                if (images.begin_change) images.begin_change();
            }
            ~reference_change()
            {
                if (images.end_change) images.end_change(false);
            }
        };
    } // namespace

    void reference_images::add_image(texture_id tex, amal::vec2 dims, const reference_state &state)
    {
        if (dims.x <= 0 || dims.y <= 0) return;
        _images.push_back({state, tex, dims});
        if (state.selected) _anchor = _active = count() - 1;
    }

    void reference_images::refresh(reference_layout mode)
    {
        _mode = mode;
        if (mode == reference_layout::focus && !_images.empty() && _images[_active].hidden)
        {
            // Prefer a selected thumbnail, then the next image that can occupy the focus slot.
            u32 next = ~0u;
            for (u32 j = 1; j < count(); ++j)
            {
                const u32 i = (_active + j) % count();
                const auto &candidate = _images[i];
                if (candidate.hidden || candidate.locked) continue;
                if (next == ~0u || candidate.selected) next = i;
                if (candidate.selected) break;
            }
            const bool transfer = _images[_active].selected;
            _images[_active].selected = false;
            if (_anchor == _active) _anchor = ~0u;
            if (next != ~0u)
            {
                _active = next;
                if (transfer) _images[next].selected = true;
                if (_images[next].selected) _anchor = next;
            }
        }
        _order.clear();
        for (u32 i = 0; i < count(); ++i)
        {
            auto &e = _images[i];
            const bool focus = !e.locked && mode == reference_layout::focus;
            if (focus != e.focused)
            {
                e.focus_shift = {0.f};
                e.focus_pose = {};
                e.focused = focus;
            }
            if (!e.hidden && !e.locked && (focus ? i != _active : e.aligned)) _order.push_back(i);
        }
        arrange();
        changed();
    }

    void reference_images::remove_selected()
    {
        _before_edit.clear();
        for (u32 i = count(); i > 0; --i)
        {
            if (_images[i - 1].selected)
            {
                discard(_images[i - 1]);
                _images.erase(_images.begin() + i - 1);
            }
        }
        _active = 0;
        _anchor = ~0u;
        if (empty()) _mode = reference_layout::free;
        refresh();
    }

    void reference_images::reset_selection()
    {
        reference_change change(*this);
        for (auto &e : _images)
        {
            if (!e.selected) continue;
            e.opacity = 1.f;
            e.options &= u8(reference_option::foreground);
            e.focus_pose.degrees = 0.f;
            (e.aligned ? e.arranged : e.normal).degrees = 0.f;
        }
        changed();
    }

    void reference_images::set_option(reference_option option, bool enabled)
    {
        reference_change change(*this);
        const auto group = selection();
        if ((option == reference_option::tile_h || option == reference_option::tile_v) && group.count != 1)
        {
            if (on_changed) on_changed();
            return;
        }
        for (auto &e : _images)
        {
            if (!e.selected) continue;
            if (option == reference_option::flip_h || option == reference_option::flip_v) e.options ^= u8(option);
            else if (enabled) e.options |= u8(option);
            else e.options &= ~u8(option);
        }
        changed();
    }

    void reference_images::set_view(u32 view)
    {
        reference_change change(*this);
        acul::vector<entry *> placed;
        for (auto &e : _images)
        {
            if (!e.selected || e.view == view) continue;
            const bool toggle = !view || !e.view;
            const auto from = area(e);
            e.view = view;
            // Locked images already have a world anchor. Switching between two named views
            // keeps the position relative to the view, while Solo preserves screen space.
            if (!toggle || e.locked) continue;
            const auto to = area(e);
            if (from.size.x <= 0 || from.size.y <= 0 || to.size.x <= 0 || to.size.y <= 0 ||
                (from.offset == to.offset && from.size == to.size))
                continue;
            e.normalized.offset = (from.offset - to.offset + e.normalized.offset * from.size) / to.size;
            e.normalized.size = e.normalized.size * from.size / to.size;
            if ((e.aligned || e.focused) && e.drawable) placed.push_back(&e);
        }
        arrange();
        for (auto *e : placed)
        {
            // Compacted Focus thumbnails follow their strip.
            if (e->focused && e != &_images[_active]) continue;
            const auto fit = amal::min(e->slot.size.x / e->dimensions.x, e->slot.size.y / e->dimensions.y);
            if (fit <= 0.f) continue;
            auto &offset = e->focused ? e->focus_shift : e->shift;
            offset = e->quad.center - (e->slot.offset + e->slot.size * .5f);
            transform(*e).scale = 2.f * e->quad.half.x / (e->dimensions.x * fit);
        }
        changed();
    }

    amal::rect reference_images::area(const entry &e) const
    {
        return e.view && view_bounds ? view_bounds(e.view) : amal::rect{{0.f}, size()};
    }

    void reference_images::redraw_projection()
    {
        // Showing a hidden canvas restores visibility before layout assigns its origin.
        if (!visible() || position_undefined(position()) || size().x <= 0 || size().y <= 0) return;
        detail::get_context().dirty_flags |= dirty_flags::hit_rect_update;
        redraw_external(true);
    }

    void reference_images::changed()
    {
        redraw_projection();
        if (on_changed) on_changed();
    }

    reference_selection reference_images::selection() const
    {
        reference_selection result;
        amal::vec2 lower{}, upper{}, direction{};
        for (const auto &e : _images)
        {
            if (!e.selected) continue;
            const auto corner = e.bounds.offset + e.bounds.size;
            lower = result.count ? amal::min(lower, e.bounds.offset) : e.bounds.offset;
            upper = result.count ? amal::max(upper, corner) : corner;
            result.opacity += e.opacity;
            result.locked += e.locked;
            result.options |= e.options;
            if (!result.count) result.view = e.view;
            else if (result.view != e.view) result.view = reference_selection::mixed_view;
            result.rotation = transform(e).degrees;
            const auto angle = result.rotation * (tau / 360.f);
            direction += amal::vec2{amal::cos(angle), amal::sin(angle)};
            ++result.count;
        }
        if (!result.count) return result;
        result.bounds = {lower, upper - lower};
        result.opacity /= result.count;
        if (result.count > 1)
            result.rotation =
                amal::length(direction) < .00001f ? rotation() : amal::atan2(direction.y, direction.x) * (360.f / tau);
        return result;
    }

    void reference_images::shift(entry &e, amal::vec2 delta)
    {
        if (!e.aligned && (e.locked || _mode != reference_layout::focus))
        {
            const auto extent = area(e).size;
            if (extent.x > 0 && extent.y > 0) e.normalized.offset += delta / extent;
        }
        else if (e.focused) e.focus_shift += delta;
        else e.shift += delta;
    }

    void reference_images::move_selection(amal::vec2 delta)
    {
        reference_change change(*this);
        for (auto &e : _images)
            if (e.selected) shift(e, delta);
        changed();
    }

    void reference_images::begin_edit()
    {
        if (begin_change) begin_change();
        _saved_alignment.clear();
        _before_edit.clear();
        const auto group = selection();
        _edit_opacity = group.opacity;
        _edit_scale = scale();
        const auto pivot = group.bounds.offset + group.bounds.size * .5f;
        for (u32 i = 0; i < count(); ++i)
        {
            const auto &e = _images[i];
            if (e.selected)
                _before_edit.push_back({i, transform(e), e.normalized.offset, e.focused ? e.focus_shift : e.shift,
                                        e.bounds.offset + e.bounds.size * .5f - pivot, e.opacity});
        }
    }

    void reference_images::end_edit(bool cancelled)
    {
        if (!_saved_alignment.empty())
        {
            if (cancelled && _saved_alignment.size() == count())
            {
                for (u32 i = 0; i < count(); ++i) static_cast<reference_state &>(_images[i]) = _saved_alignment[i];
                refresh(_saved_layout);
            }
            _saved_alignment.clear();
            _before_edit.clear();
            if (end_change) end_change(cancelled);
            return;
        }
        if (cancelled)
            for (const auto &saved : _before_edit)
            {
                auto &e = _images[saved.index];
                transform(e) = saved.pose;
                e.normalized.offset = saved.offset;
                (e.focused ? e.focus_shift : e.shift) = saved.shift;
                e.opacity = saved.opacity;
            }
        _before_edit.clear();
        if (cancelled) changed();
        if (end_change) end_change(cancelled);
    }

    void reference_images::set_transform(f32 degrees, f32 scale)
    {
        reference_change change(*this);
        const auto group = selection();
        if (!group.count || group.mixed_space()) return;
        const auto pivot = group.bounds.offset + group.bounds.size * .5f;
        const f32 ratio = amal::clamp(scale, .01f, 100.f) / this->scale();
        const f32 turn = degrees - rotation();
        const f32 angle = turn * (tau / 360.f);
        const amal::vec2 x{amal::cos(angle), amal::sin(angle)}, y{-x.y, x.x};
        for (auto &e : _images)
        {
            if (!e.selected) continue;
            auto &pose = transform(e);
            pose.degrees += turn;
            pose.scale = amal::clamp(pose.scale * ratio, .01f, 100.f);
            if (group.count > 1)
            {
                const auto offset = e.bounds.offset + e.bounds.size * .5f - pivot;
                shift(e, (x * offset.x + y * offset.y) * ratio - offset);
            }
        }
        changed();
    }

    void reference_images::set_edit_scale(f32 ratio)
    {
        if (_before_edit.empty() || selection().mixed_space()) return;
        ratio = amal::clamp(ratio, .01f / _edit_scale, 100.f / _edit_scale);
        for (const auto &saved : _before_edit)
        {
            auto &e = _images[saved.index];
            transform(e).scale = amal::clamp(saved.pose.scale * ratio, .01f, 100.f);
            e.normalized.offset = saved.offset;
            (e.focused ? e.focus_shift : e.shift) = saved.shift;
            if (_before_edit.size() > 1) shift(e, saved.relative_center * (ratio - 1.f));
        }
        changed();
    }

    void reference_images::set_opacity(f32 value)
    {
        reference_change change(*this);
        if (!_before_edit.empty())
        {
            const f32 delta = value - _edit_opacity;
            for (const auto &saved : _before_edit)
                _images[saved.index].opacity = amal::clamp(saved.opacity + delta, 0.f, 1.f);
            changed();
            return;
        }
        const f32 delta = value - opacity();
        for (auto &e : _images)
            if (e.selected) e.opacity = amal::clamp(e.opacity + delta, 0.f, 1.f);
        changed();
    }

    void reference_images::select_all(bool value, u32 view)
    {
        _anchor = ~0u;
        for (u32 i = 0; i < count(); ++i)
        {
            auto &e = _images[i];
            e.selected = value && e.available(view);
            if (e.selected && (_anchor == ~0u || i == _active)) _anchor = i;
        }
        if (_anchor != ~0u && _anchor != _active) return activate(_anchor, false);
        changed();
    }

    void reference_images::show_image(u32 index, bool show)
    {
        reference_change change(*this);
        if (index >= count()) return;
        _images[index].hidden = !show;
        if (!show && _mode == reference_layout::focus && index != _active)
        {
            _images[index].selected = false;
            if (_anchor == index) _anchor = _images[_active].selected ? _active : ~0u;
        }
        refresh();
    }

    void reference_images::show_all(bool show)
    {
        reference_change change(*this);
        for (auto &e : _images)
        {
            e.hidden = !show;
            if (!show && _mode == reference_layout::focus) e.selected = false;
        }
        if (!show && _mode == reference_layout::focus) _anchor = ~0u;
        refresh();
    }

    void reference_images::set_locked(bool value)
    {
        reference_change change(*this);
        if (_active >= _images.size()) return;
        for (auto &e : _images)
        {
            if (e.selected && e.locked != value)
            {
                if (e.aligned || e.locked || _mode == reference_layout::focus)
                {
                    const auto region = area(e);
                    if (region.size.x > 0 && region.size.y > 0 && e.quad.half.x > 0)
                    {
                        e.normalized.size = e.quad.half * 2.f / region.size;
                        e.normalized.offset = (e.quad.center - region.offset) / region.size - e.normalized.size * .5f;
                        e.normal = {transform(e).degrees, 1.f};
                    }
                    e.aligned = false;
                    e.shift = {0.f};
                }
                e.locked = value;
            }
        }
        refresh();
    }
    void reference_images::set_layout(reference_layout mode, u32 view)
    {
        reference_change change(*this);
        if (mode == reference_layout::align) return adjust_alignment(0.f, view);
        refresh(mode);
    }

    f32 reference_images::alignment_scale(u32 view) const
    {
        for (const auto &e : _images)
            if (!e.hidden && e.aligned && !e.locked && e.available(view)) return e.alignment_scale;
        return 1.f;
    }

    void reference_images::adjust_alignment(f32 turns, u32 view)
    {
        reference_change change(*this);
        const bool start = turns == 0.f || _saved_alignment.empty();
        if (turns != 0.f && start)
        {
            _saved_layout = _mode;
            for (const auto &e : _images) _saved_alignment.push_back(e);
        }
        const f32 scale = turns == 0.f ? 1.f : amal::clamp(alignment_scale(view) - turns, .05f, 1.f);
        bool any = false;
        for (auto &e : _images)
        {
            if (e.hidden || e.locked || !e.available(view)) continue;
            any = true;
            if (start)
            {
                // Keep the orientation used to pack the slot independent of later edits to the live pose.
                e.normal.degrees = transform(e).degrees;
                e.arranged = {e.normal.degrees, 1.f};
                e.shift = {0.f};
                e.aligned = true;
            }
            e.alignment_scale = scale;
        }
        if (!any) return;
        if (start) return refresh(reference_layout::align);
        arrange();
        changed();
    }

    style_update_flags reference_images::update_style()
    {
        if (!strip_style) return style_update_flags::none;
        auto *theme = get_theme();
        const auto &style = theme->get_style(
            theme->get_resolved_style(strip_style, id(), parent() ? parent()->id() : 0u, style_state::normal));
        _wrap_color = style.border_color();
        _margin = style.margin();
        _gap = style.inline_spacing();
        _width = style.width();
        const auto *align = style.align_settings();
        const auto flags = align ? child_layout_flags(align->flags) : default_child_layout_flags();
        _align.x = flags & child_layout_flags::aright ? 1.f : flags & child_layout_flags::hcenter ? .5f : 0.f;
        _align.y = flags & child_layout_flags::bottom ? 1.f : flags & child_layout_flags::vcenter ? .5f : 0.f;
        arrange();
        return style_update_flags::redraw;
    }
    void reference_images::arrange()
    {
        if (_images.empty() || (_mode == reference_layout::free && _order.empty())) return;
        // In single view, solo and shared references occupy the same strip.
        auto target_of = [this](const entry &e) {
            if (!e.view) return 0u;
            const auto region = area(e);
            return region.offset == amal::vec2{0.f} && region.size == size() ? 0u : e.view;
        };
        auto place = [&](u32 target) {
            const auto region = target && view_bounds ? view_bounds(target) : amal::rect{{0.f}, size()};
            const auto view = region.size;
            if (view.x <= 0 || view.y <= 0) return;
            const amal::vec2 pad{amal::min(_margin.x, view.x * .25f), amal::min(_margin.y, view.y * .25f)};
            const auto area =
                view - pad - amal::vec2{amal::min(_margin.z, view.x * .25f), amal::min(_margin.w, view.y * .25f)};
            const bool focus = _mode == reference_layout::focus;
            const bool large = focus && !_images[_active].hidden &&
                               !_images[_active].locked && target_of(_images[_active]) == target;
            u32 count = 0;
            f32 ratio = 0.f, scaled_ratio = 0.f;
            for (auto index : _order)
            {
                auto &e = _images[index];
                if (target_of(e) != target) continue;
                ++count;
                const f32 angle = focus ? 0.f : e.normal.degrees * (tau / 360.f);
                const f32 c = amal::abs(amal::cos(angle)), s = amal::abs(amal::sin(angle));
                const auto dims = e.dimensions;
                e.slot.size = {c * dims.x + s * dims.y, s * dims.x + c * dims.y};
                const f32 aspect = e.slot.size.y / e.slot.size.x;
                ratio += aspect;
                scaled_ratio += aspect * (focus ? 1.f : e.alignment_scale);
            }
            if (!count)
            {
                if (large) _images[_active].slot = {region.offset + pad, area};
                return;
            }
            const f32 gap = amal::min(_gap, area.y / (2.f * count));
            const f32 space = gap * (count - 1);
            const f32 width = amal::min(amal::min(_width, area.x * (focus ? .3f : 1.f)), (area.y - space) / ratio);
            amal::vec2 pos = region.offset + pad + _align * (area - amal::vec2{0.f, width * scaled_ratio + space});
            for (auto index : _order)
            {
                auto &e = _images[index];
                if (target_of(e) != target) continue;
                const f32 w = width * (focus ? 1.f : e.alignment_scale);
                pos.x = region.offset.x + pad.x + _align.x * (area.x - w);
                // Fit the rotated bounds, but draw the original rectangle at their center.
                const f32 factor = w / e.slot.size.x;
                const auto bounds = e.slot.size * factor;
                const auto size = e.dimensions * factor;
                e.slot = {pos + (bounds - size) * .5f, size};
                pos.y += bounds.y + gap;
            }
            if (large)
            {
                const f32 strip = amal::min(width + gap, area.x);
                const bool left = _align.x < .5f;
                const f32 available = _align.x == .5f ? (area.x - strip) * .5f : area.x - strip;
                _images[_active].slot = {region.offset + pad + amal::vec2{left ? strip : 0.f, 0.f},
                                         {available, area.y}};
            }
        };
        acul::vector<u32> targets;
        for (const auto &e : _images)
        {
            if (e.hidden || e.locked || !(e.aligned || e.focused)) continue;
            const u32 target = target_of(e);
            if (acul::find(targets.begin(), targets.end(), target) != targets.end()) continue;
            targets.push_back(target);
            place(target);
        }
    }
    void reference_images::update_layout(bool known)
    {
        widget::update_layout(known);
        arrange();
        rebuild_clip_rects();
        if (!_images.empty() && on_changed) on_changed();
    }
    void reference_images::rebuild_clip_rects()
    {
        set_clip_id(parent()->content_clip_id());
        _clips.clear();
    }
    void reference_images::reset_draw_records()
    {
        for (auto &e : _images)
        {
            e.image = {};
            e.frame = {};
        }
    }
    void reference_images::discard(entry &e)
    {
        if (e.frame.render_id != AUIK_INVALID_DRAW_DATA_ID)
            invalidate_render_draw(frame_stream ? frame_stream : get_primary_vertex_stream(), e.frame);
        if (e.image.render_id != AUIK_INVALID_DRAW_DATA_ID)
            invalidate_render_draw(image_stream ? image_stream : get_primary_textured_vertex_stream(), e.image);
        invalidate_hit_rect(e.frame);
        e.frame = {};
        e.image = {};
    }

    void reference_images::draw(draw_ctx &ctx)
    {
        if (_images.empty()) return;
        detail::depth_cursor depths(depth_range(), depth_requirement());
        const f32 underlay = detail::next_depth(depths.next());
        const f32 back = detail::next_depth(depths.next()), front = detail::next_depth(depths.next());
        const f32 selected = detail::next_depth(depths.next()), top = detail::next_depth(depths.next());
        const auto origin = position();
        for (u32 i = 0; i < _images.size(); ++i)
        {
            auto &e = _images[i];
            const bool active = i == _active;
            const bool free = !e.aligned && (e.locked || _mode != reference_layout::focus);
            const bool compact = _mode == reference_layout::focus && !e.locked && !active;
            const auto region = area(e);
            const auto [pad, extent_px] = region;
            amal::rect slot =
                free ? amal::rect{pad + extent_px * e.normalized.offset, extent_px * e.normalized.size} : e.slot;
            if (!free) slot.offset += e.focused ? e.focus_shift : e.shift;
            const auto &pose = transform(e);
            const f32 factor = amal::max(0.f, amal::min(slot.size.x / e.dimensions.x, slot.size.y / e.dimensions.y));
            auto half = e.dimensions * (factor * (compact ? 1.f : pose.scale) * .5f);
            const f32 angle = compact ? 0.f : pose.degrees * (tau / 360.f);
            const amal::vec2 x{amal::cos(angle), amal::sin(angle)}, y{-x.y, x.x};
            auto center = slot.offset + slot.size * .5f;
            center.x = amal::clamp(center.x, 0.f, size().x);
            center.y = amal::clamp(center.y, 0.f, size().y);
            e.quad = {center, half, x};
            if (e.locked && project) project(i, e.quad);
            center = e.quad.center;
            half = e.quad.half;
            const auto extent = amal::abs(x * half.x) + amal::abs(y * half.y);
            e.bounds = {center - extent, extent * 2.f};
            e.drawable = false;
            if (e.hidden || half.x <= 0 || half.y <= 0 || extent_px.x <= 0 || extent_px.y <= 0)
            {
                discard(e);
                continue;
            }
            center += origin;
            auto r = rect();
            if (e.view)
            {
                while (_clips.size() < e.view) _clips.push_back(0xffffu);
                auto &clip = _clips[e.view - 1];
                const auto pos = origin + pad;
                const amal::vec4 bounds{pos.x, pos.y, extent_px.x, extent_px.y};
                if (clip == 0xffffu) clip = push_clip_rect(bounds);
                else if (clip_rect(clip) != bounds) update_clip_rect(clip, bounds);
                r.clip_id = clip;
            }
            r.bounds = {center - extent, extent * 2.f};
            r.id.element_id = i + 1;
            r.depth = active ? selected : back;
            r.hit_depth = r.depth;

            constexpr amal::vec2 uv[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            e.drawable = true;
            const auto alpha = static_cast<u8>(e.opacity * 255.f + .5f);
            const auto tint = detail::pack_rgba8(255, 255, 255, alpha);
            auto &corners = e.corners;
            for (u32 j = 0; j < 4; ++j)
            {
                const auto local = (uv[j] * 2.f - amal::vec2{1.f}) * half;
                auto coord = uv[j];
                if (e.has(reference_option::flip_h)) coord.x = 1.f - coord.x;
                if (e.has(reference_option::flip_v)) coord.y = 1.f - coord.y;
                corners[j] = {center + x * local.x + y * local.y, active ? top : front, 0.f, coord, r.clip_id, tint};
            }
            _vertices.clear();
            _indices.clear();
            const bool selected_image = e.selected;
            const bool outlined = e.missing || e.has(reference_option::wrap);
            const auto stroke = editing ? (selected_image ? accent() : detail::pack_rgba8(51, 51, 51, 255))
                                        : (outlined ? _wrap_color : 0u);
            const f32 width = editing ? 2.f * dpi : (outlined ? dpi : 0.f);
            const bool visual = !external_visual && e.texture.handle && e.has(reference_option::foreground);
            detail::append_bordered_quad(_vertices, _indices, center, half, x, width, r.depth,
                                         visual ? detail::pack_rgba8(30, 30, 31, alpha) : 0u, stroke, r.clip_id);
            // Shared scene backgrounds mask the grid dividers without occluding foreground references.
            const bool mask = !e.view && !visual && (e.texture.handle || e.missing) && alpha && !e.has(reference_option::wrap);
            if (mask)
                for (u32 j = 0; j < 6; ++j) _vertices[_indices[j]].z_order = underlay;
            else if (!visual)
                // Retained batches have fixed index counts. Collapse the fill triangles when unused.
                for (u32 j = 0; j < 6; ++j) _indices[j] = 0u;
            vertex_stream_batch_data frame{_vertices.data(), _indices.data(), u32(_vertices.size()),
                                           u32(_indices.size())};
            emit_vertex_stream_batch(ctx, frame_stream ? frame_stream : get_primary_vertex_stream(), e.frame, frame, r,
                                     editing && can_emit_hit(ctx), false);
            if (!visual)
            {
                if (e.image.render_id != AUIK_INVALID_DRAW_DATA_ID)
                    invalidate_render_draw(image_stream ? image_stream : get_primary_textured_vertex_stream(), e.image);
                e.image = {};
                continue;
            }
            auto tex = e.texture;
            tex.bind_slot = get_texture_bind_slot(tex.handle);
            if (tex.bind_slot == AUIK_INVALID_DRAW_DATA_ID) continue;
            auto data = batch(i);
            data.texture_id = tex;
            r.depth = active ? top : front;
            emit_context_draw(ctx, image_stream ? image_stream : get_primary_textured_vertex_stream(), e.image, &data,
                              r, false);
        }
        if (on_drawn) on_drawn();
    }

    void reference_images::on_click(mouse_key key, key_press_state state, u32 count)
    {
        if (editing && wheel && key == mouse_key::middle) wheel->on_click(key, state, count);
        if (!editing || key != mouse_key::left || state != key_press_state::press) return;
        if (!select_at(get_mouse_pos()) && wheel) wheel->move_to(get_mouse_pos());
    }
    bool reference_images::select_at(amal::vec2 screen)
    {
        if (!editing || _images.empty()) return false;
        const auto point = screen - position();
        auto contains = [&](u32 i) {
            const auto &e = _images[i];
            if (!e.drawable || e.hidden) return false;
            const auto region = area(e);
            const auto local = point - region.offset;
            if (local.x < 0 || local.y < 0 || local.x >= region.size.x || local.y >= region.size.y) return false;
            const auto delta = point - e.quad.center;
            const auto axis = e.quad.axis;
            return amal::abs(amal::dot(delta, axis)) < e.quad.half.x &&
                   amal::abs(amal::dot(delta, amal::vec2{-axis.y, axis.x})) < e.quad.half.y;
        };
        // The active image is drawn last within its own layer only.
        for (auto layer : {reference_layer::foreground, reference_layer::wrap, reference_layer::background})
        {
            if (_images[_active].layer() == layer && contains(_active))
            {
                select(_active);
                return true;
            }
            for (u32 i = count(); i > 0; --i)
            {
                if (i - 1 != _active && _images[i - 1].layer() == layer && contains(i - 1))
                {
                    select(i - 1);
                    return true;
                }
            }
        }
        return false;
    }
    void reference_images::select_image(u32 i, key_mode mods)
    {
        if (i >= count()) return;
        if (mods & key_mode::alt)
        {
            _images[i].selected = false;
            if (_anchor == i) _anchor = ~0u;
            if (i == _active)
                for (u32 j = 0; j < count(); ++j)
                    if (_images[j].selected) return activate(j, false);
            changed();
            return;
        }
        const bool range = (mods & key_mode::shift) && _anchor < count();
        if (!range) _anchor = i;
        const u32 first = amal::min(i, _anchor), last = amal::max(i, _anchor);
        for (u32 j = 0; j < count(); ++j)
            _images[j].selected = (j >= first && j <= last) || ((mods & key_mode::control) && _images[j].selected);
        activate(i, false);
    }

    void reference_images::select(u32 i)
    {
        if (!_images[i].selected && !(detail::get_io().active_mods & (key_mode::shift | key_mode::control)))
            for (auto &e : _images) e.selected = false;
        _anchor = i;
        activate(i, true);
    }

    void reference_images::activate(u32 i, bool reposition)
    {
        const auto previous = _active;
        _active = i;
        _images[i].selected = true;
        if (_mode == reference_layout::focus && i != previous)
        {
            if (_images[i].locked || _images[previous].locked || _images[i].hidden || _images[previous].hidden)
            {
                refresh();
                return;
            }
            for (auto &index : _order)
                if (index == i)
                {
                    index = previous;
                    break;
                }
            const auto shift = _images[previous].focus_shift;
            _images[previous].focus_shift = _images[i].focus_shift;
            _images[i].focus_shift = shift;
            arrange();
        }
        else if (wheel && reposition) wheel->move_to(get_mouse_pos());
        changed();
    }
    void reference_images::on_drag(const amal::vec2 &delta, key_press_state state)
    {
        const auto &io = detail::get_io();
        if (state == key_press_state::release)
        {
            if (_moving && end_change) end_change(false);
            _moving = false;
            return;
        }
        if (io.drag_key_flags & mouse_key::middle) return;
        if (!editing || _active >= _images.size()) return;
        auto &entry = _images[_active];
        if (entry.bounds.size.x <= 0 || entry.bounds.size.y <= 0) return;
        if (state == key_press_state::press)
        {
            const auto group = selection();
            if (!group.count || group.mixed_space()) return;
            // Intersect allowed translations so references in different views move as one group.
            _drag_min = -size();
            _drag_max = size();
            if (!group.locked)
                for (const auto &e : _images)
                {
                    if (!e.selected || e.hidden) continue;
                    const auto region = area(e);
                    if (region.size.x <= 0.f || region.size.y <= 0.f) continue;
                    const auto lower = region.offset - e.quad.center;
                    _drag_min = amal::max(_drag_min, amal::min(lower, amal::vec2{0.f}));
                    _drag_max = amal::min(_drag_max, amal::max(lower + region.size, amal::vec2{0.f}));
                }
            _moving = true;
            if (begin_change) begin_change();
            _drag_delta = _drag_applied = {0.f};
        }
        else if (!_moving) return;
        _drag_delta += delta;
        auto target = _drag_delta;
        if (io.active_mods & key_mode::shift)
        {
            if (amal::abs(target.x) >= amal::abs(target.y)) target.y = 0.f;
            else target.x = 0.f;
        }
        if (!entry.locked)
        {
            target = amal::min(amal::max(target, _drag_min), _drag_max);
        }
        const auto movement = target - _drag_applied;
        _drag_applied = target;
        if (wheel) wheel->move_by(movement);
        move_selection(movement);
    }
} // namespace auik::guizmo
