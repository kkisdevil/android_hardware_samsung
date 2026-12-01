// YuZora-written minimal minui shims (run #375 fix).
//
// Run #374 died at the final android.hardware.health-service.samsung link
// (99% 1415/1424) on 20 x `ld.lld: error: undefined symbol: _Z...` (gr_* +
// ev_*), then lld stopped at its 20-error limit. Call-site enumeration over
// the r32 healthd sources — the ONLY minui consumers in the link
// (system/core/healthd/healthd_draw.cpp + healthd_mode_charger.cpp) — gives
// the full set: 17 gr_* + 7 ev_* + 2 res_* = 26 symbols. lld showed 20 of
// them and stopped before ev_wait, ev_sync_key_state, ev_sync_sw_state,
// ev_dispatch, res_create_display_surface and
// res_create_multi_display_surface.
//
// The definitions live in the real minui .cpp sources
// (bootable/recovery/minui, UNSYNCED — never sync it); vendoring the real
// sources would drag in the DRM/FBDEV backends + libpng, so this file
// defines minimal no-op shims instead, in the same class as the AOR math /
// string shims (#363/#366) and the scudo shims (#359).
//
// Semantics are the honest "no graphics/input backend" answers, and every
// caller handles them:
//  - gr_init() returns -1, so HealthdDraw::Create() returns nullptr and
//    Charger::InitHealthdDraw() runs charger mode headless (no drawing).
//  - ev_init() returns -1, so Charger::OnInit() skips epoll registration.
//  - res_create_*() return -1, so OnInit() logs and continues with a NULL
//    surface / 0 frames.
//  - gr_sys_font() returns nullptr (HealthdDraw logs "No system font" and
//    continues); gr_fb_width()/gr_fb_height() return 0; gr_measure() /
//    gr_init_font() / gr_font_size() return -1; gr_get_width() /
//    gr_get_height() return 0; gr_has_multiple_connectors() returns false.
//  - ev_get_input() / ev_wait() return -1 (no input events, no dispatch);
//    ev_sync_key_state() / ev_sync_sw_state() return 0 (nothing to sync).
//  - All void functions are no-ops.
//
// The file deliberately does NOT include <minui/minui.h>: that header pulls
// in <android-base/macros.h> + <android-base/unique_fd.h> (system/libbase),
// which has no windows variant, and the libminui stub builds one (target:
// { windows: { enabled: true } }). The declarations below use exactly the
// same types as the vendored header
// (yuzora-stubs/include/minui/minui.h, byte-exact AOSP r32), so the
// definitions mangle identically to the declarations the consumers saw.
// Only <functional> (ev_callback / ev_set_*_callback) + <cstdint>
// (uint32_t) are included — NDK STL headers, available in every variant.
//
// Proven locally BEFORE upload: g++ -std=gnu++20 -Werror compiles clean;
// nm = exactly 26 T symbols, zero undefined refs; a second proof TU that
// includes the real vendored minui.h links against this file
// (declaration/definition match, including the std::function signatures).

#include <cstdint>
#include <functional>

// Forward declarations matching bootable/recovery/minui/include/minui/minui.h
// (AOSP android-15.0.0_r32). Only pointers to these types cross the ABI
// here, so incomplete types are sufficient — and the mangled names depend
// only on the type names, which match exactly.
class GRSurface;
struct GRFont;
enum class GRRotation : int;
struct input_event;

// Same types as minui.h's ev_callback / ev_set_key_callback /
// ev_set_sw_callback (std::function<int(int, uint32_t)> and
// std::function<int(int, int)>); the yuzora_ prefix keeps the aliases
// distinct from the header's names.
using yuzora_ev_callback = std::function<int(int, std::uint32_t)>;
using yuzora_ev_set_key_callback = std::function<int(int, int)>;
using yuzora_ev_set_sw_callback = std::function<int(int, int)>;

// ---- Graphics (gr_*) — no backend in this build. ----

int gr_init() {
    return -1;
}

const GRFont* gr_sys_font() {
    return nullptr;
}

int gr_font_size(const GRFont* /*font*/, int* /*x*/, int* /*y*/) {
    return -1;
}

int gr_init_font(const char* /*name*/, GRFont** /*dest*/) {
    return -1;
}

int gr_measure(const GRFont* /*font*/, const char* /*s*/) {
    return -1;
}

int gr_fb_width() {
    return 0;
}

int gr_fb_height() {
    return 0;
}

unsigned int gr_get_width(const GRSurface* /*surface*/) {
    return 0;
}

unsigned int gr_get_height(const GRSurface* /*surface*/) {
    return 0;
}

bool gr_has_multiple_connectors() {
    return false;
}

void gr_flip() {
}

void gr_fb_blank(bool /*blank*/, int /*index*/) {
}

void gr_rotate(GRRotation /*rotation*/) {
}

void gr_clear() {
}

void gr_color(unsigned char /*r*/, unsigned char /*g*/, unsigned char /*b*/,
              unsigned char /*a*/) {
}

void gr_blit(const GRSurface* /*source*/, int /*sx*/, int /*sy*/, int /*w*/,
             int /*h*/, int /*dx*/, int /*dy*/) {
}

void gr_text(const GRFont* /*font*/, int /*x*/, int /*y*/, const char* /*s*/,
             bool /*bold*/) {
}

// ---- Input events (ev_*) — no backend in this build. ----

int ev_init(yuzora_ev_callback /*input_cb*/, bool /*allow_touch_inputs*/) {
    return -1;
}

int ev_get_epollfd() {
    return -1;
}

int ev_get_input(int /*fd*/, std::uint32_t /*epevents*/, input_event* /*ev*/) {
    return -1;
}

int ev_wait(int /*timeout*/) {
    return -1;
}

void ev_dispatch() {
}

int ev_sync_key_state(const yuzora_ev_set_key_callback& /*set_key_cb*/) {
    return 0;
}

int ev_sync_sw_state(const yuzora_ev_set_sw_callback& /*set_sw_cb*/) {
    return 0;
}

// ---- Resources (res_*) — no PNG backend in this build. ----

int res_create_display_surface(const char* /*name*/, GRSurface** /*pSurface*/) {
    return -1;
}

int res_create_multi_display_surface(const char* /*name*/, int* /*frames*/,
                                     int* /*fps*/, GRSurface*** /*pSurface*/) {
    return -1;
}
