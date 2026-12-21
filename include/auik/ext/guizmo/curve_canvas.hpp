#pragma once

#include <acul/type_traits.hpp>
#include <auik-ext-guizmo/symbol_export.h>
#include <auik/ext/guizmo/curve.hpp>
#include <auik/ext/guizmo/grid.hpp>
#include <auik/widgets/containers.hpp>
#include <auik/widgets/rubber_band.hpp>

#define AUIK_TAG_GUIZMO_CURVE_CANVAS 0xFF39D5A4u

namespace auik::guizmo
{
    struct curve_canvas_flags_scope
    {
        enum enum_type
        {
            none = 0x0,
            rubber_band = 0x1
        };
    };

    ACUL_ENUM_FLAGS(curve_canvas_flags);

    class curve_canvas final : public block
    {
    public:
        AUIK_EXT_GUIZMO_EXPORT
        curve_canvas(u32 id, class grid *grid, class curve *curve,
                     curve_canvas_flags canvas_flags = curve_canvas_flags::rubber_band,
                     const amal::vec2 &inline_size = AUIK_SIZE_FILL,
                     struct widget_flags widget_flags = get_default_widget_flags() | widget_flags::hittable);

        class grid *grid() const { return _grid; }
        class curve *curve() const { return _curve; }
        AUIK_EXT_GUIZMO_EXPORT class control_curve *control_curve() const;
        class rubber_band *rubber_band() const { return _rubber_band; }
        curve_canvas_flags canvas_flags() const { return _canvas_flags; }
        bool rubber_band_enabled() const { return _canvas_flags & curve_canvas_flags::rubber_band; }
        AUIK_EXT_GUIZMO_EXPORT void set_rubber_band_enabled(bool enabled);
        AUIK_EXT_GUIZMO_EXPORT void set_clamp(const amal::vec2 &minimum, const amal::vec2 &maximum);
        AUIK_EXT_GUIZMO_EXPORT void clear_clamp();
        AUIK_EXT_GUIZMO_EXPORT void reset_clamp_to_view();
        AUIK_EXT_GUIZMO_EXPORT void rebuild_clip_rects() override;
        AUIK_EXT_GUIZMO_EXPORT void reset_draw_records() override;
        AUIK_EXT_GUIZMO_EXPORT void draw(draw_ctx &ctx) override;
        AUIK_EXT_GUIZMO_EXPORT void on_click(mouse_key key, key_press_state state, u32 click_count) override;
        AUIK_EXT_GUIZMO_EXPORT void on_drag(const amal::vec2 &delta, key_press_state state) override;
        u32 signature() const noexcept override { return AUIK_TAG_GUIZMO_CURVE_CANVAS; }

    private:
        void commit_rubber_band();

        class grid *_grid = nullptr;
        class curve *_curve = nullptr;
        class rubber_band *_rubber_band = nullptr;
        draw_data_id _hit_draw{};
        curve_canvas_flags _canvas_flags = curve_canvas_flags::none;
        key_mode _selection_mods{};
    };

    inline curve_canvas *make_curve_canvas(u32 id, class grid *grid, class curve *curve,
                                           curve_canvas_flags canvas_flags = curve_canvas_flags::rubber_band,
                                           const amal::vec2 &inline_size = AUIK_SIZE_FILL)
    {
        return acul::alloc<curve_canvas>(id, grid, curve, canvas_flags, inline_size);
    }
} // namespace auik::guizmo
