/* Optional game-side policies. e3d owns projection, clipping, shading and workers. */
#pragma once
#include "e3d.h"

typedef struct {
    int budget_us, scale, slow, fast;
} e3d2_profile;

/* Reserve some CPU time for simulation, input and the launcher. */
static inline e3d2_profile e3d2_init(int refresh_hz)
{
    int hz = refresh_hz >= 30 && refresh_hz <= 60 ? refresh_hz : 60;
    return (e3d2_profile){ .budget_us = 900000 / hz, .scale = 100 };
}

/* Saturating the presenter estimates its sustained throughput, not the LCD
 * pixel clock. Ignore implausible samples, e.g. a long pause in the menu. */
static inline e3d2_profile e3d2_calibrate(int sdk_hz, int present_fps10)
{
    int hz = (present_fps10 >= 300 && present_fps10 <= 605)
             ? (present_fps10 + 5) / 10 : sdk_hz;
    return e3d2_init(hz);
}

/* One mean per second, excluding lock/present. Two bad samples to step down,
 * four good ones with ample headroom to step up. Scale never changes mid-frame. */
static inline int e3d2_update(e3d2_profile *p, int render_us)
{
    p->slow = render_us > p->budget_us ? p->slow + 1 : 0;
    p->fast = render_us < p->budget_us * 3 / 5 ? p->fast + 1 : 0;
    if (p->slow >= 2) {
        p->scale = p->scale == 100 ? 85 : 70;
        p->slow = 0;
    } else if (p->fast >= 4) {
        p->scale = p->scale == 70 ? 85 : 100;
        p->fast = 0;
    }
    return p->scale;
}

/* E3D_UNLIT supplies one colour per triangle. Reuse the depth-tested flat
 * loop instead of interpolating three identical colours. Dither still needs
 * pixel positions. Never change shading on lit models, floors or wireframes. */
static inline uint32_t e3d2_material(uint32_t flags, bool enabled, bool dither)
{
    const unsigned mask = E3D_UNLIT | E3D_FLOOR | E3D_WIRE;
    if (enabled && !dither && (flags & mask) == E3D_UNLIT)
        flags |= E3D_FLAT;
    return flags;
}
