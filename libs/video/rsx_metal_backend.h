/*
 * ps3recomp - RSX -> Metal backend (macOS / Apple Silicon)
 *
 * Mirrors the entry-point shape of rsx_d3d12_backend.h so a host can select a
 * backend at build time without any other change. Unlike the D3D12 backend this
 * file is NOT gated on a platform macro: the implementation lives in
 * rsx_metal_backend.m and is only compiled into the library on Apple targets
 * (see CMakeLists.txt), so there is nothing to stub out elsewhere.
 *
 * Headless mode: set PS3RECOMP_METAL_HEADLESS=1 to render to an offscreen
 * MTLTexture with no window or NSApplication. Everything below behaves
 * identically, which is what makes the backend testable in CI on a machine
 * with no display.
 *
 * Host-surface mode: with PS3RECOMP_HOST_SURFACES set (the launcher in
 * tools/host_window sets it) the window belongs to the launcher process and
 * this process opens none and never touches NSApplication. Frames are
 * rendered on the GPU into IOSurfaces the launcher shares, and the launcher
 * shows them. Because the launcher never execs, its window stays up across
 * an exitspawn: the new image finds the launcher through the same variable.
 * See rsx_host_surface.h. If the launcher cannot be reached the backend
 * falls back to a window of its own.
 */
#ifndef PS3RECOMP_RSX_METAL_BACKEND_H
#define PS3RECOMP_RSX_METAL_BACKEND_H

#include "ps3emu/ps3types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum rsx_metal_aa_mode {
    RSX_METAL_AA_OFF,
    RSX_METAL_AA_FXAA,
    RSX_METAL_AA_SMAA,
};

typedef struct rsx_metal_present_options {
    enum rsx_metal_aa_mode aa;
    float sharpen, vibrance, contrast;
    unsigned post_scale_percent; /* 50..200; 100 is the native scanout size. */
    int stretch;
    int vsync;
} rsx_metal_present_options;

/* Queue options for the next register-file present. Thread-safe. A title
 * that does not call this API keeps the environment-based defaults. */
void rsx_metal_backend_set_present_options(const rsx_metal_present_options* options);
int rsx_metal_backend_has_register_present(void);

/* Create the device, surface and command queue, and register the backend with
 * the RSX command processor. Returns 0 on success, -1 on failure. */
int  rsx_metal_backend_init(u32 width, u32 height, const char* title);

/* Unregister, then tear down the surface and device. Safe if init failed. */
void rsx_metal_backend_shutdown(void);

/* Before replacing the process image (exitspawn): put the window's frame and
 * fullscreen state in PS3RECOMP_WINDOW_STATE so the next executable's window
 * opens in the same place. No-op headless, in host-surface mode (the window
 * outlives the exec there) or without a window. */
void rsx_metal_backend_export_window_state(void);

/* Pump the native event queue. Returns -1 when the window has been closed,
 * 0 otherwise. Always returns 0 in headless mode. In host-surface mode the
 * window is the launcher's: -1 once it is closing or the launcher is gone. */
int  rsx_metal_backend_pump_messages(void);

/* Present one frame: clear the drawable to the colour last received through the
 * RSX clear method, then hand it to the compositor. */
void rsx_metal_backend_present(void);

/* Optional diagnostics: PS3RECOMP_METAL_FPS=1 adds display FPS and frame times
 * to the native window title and stderr once per second. Call this exactly once
 * per guest FLIP submission, excluding boot redraws. It never drives rendering.
 * Without calls the separate guest submission rate stays zero. Headless mode
 * does not claim any display presentations and leaves the tracker disabled. */
void rsx_metal_backend_note_guest_frame(void);

/* For a host that keeps its frame timer in step with the screen (see
 * rsx_frame_lock.h, rsx_frame_lock_next). Only with PS3RECOMP_PRESENT_INTERVAL_MS
 * set and that interval a whole number of the screen's refreshes: how long ago
 * the window's screen last showed one of this backend's frames, and the
 * screen's refresh period, both in seconds. Returns 0 and writes nothing when
 * there is nothing to go by: pacing off or not applicable on this screen, no
 * frame shown in the last quarter second (window hidden, screen locked, V-Sync
 * off), headless. Any thread. */
int rsx_metal_backend_refresh_phase(double* since_shown_s, double* refresh_s);

/* iOS: the app owns the view. Without a layer set before init the backend renders offscreen. `layer` is a
 * CAMetalLayer*; the size is the view's in pixels. While in the background the presenting thread waits. Any thread. */
void   rsx_metal_backend_ios_set_layer(void* layer);
void   rsx_metal_backend_ios_set_size(u32 width_px, u32 height_px);
void   rsx_metal_backend_ios_set_background(int background);
double rsx_metal_backend_ios_fps(void);

/* --- test hooks ---------------------------------------------------------- */

/* The clear colour most recently set via NV4097_SET_COLOR_CLEAR_VALUE, in the
 * RSX's native ARGB8888. Lets a host assert the guest command stream actually
 * reached the backend. */
u32  rsx_metal_backend_debug_color(void);

/* Read the centre pixel of the last presented frame as BGRA8888, or 0 if
 * nothing has been presented. Headless mode only -- returns 0 with a live
 * drawable, whose contents belong to the compositor once presented. */
u32  rsx_metal_backend_readback_center(void);

/* How many draws of the last presented frame ran the guest's own vertex and
 * fragment programs rather than the built-in shader. A host mode that loads
 * programs asserts this is non-zero, because the built-in path would draw
 * the same test triangle and a pixel check alone could not tell them apart. */
u32  rsx_metal_backend_guest_draws(void);

#ifdef __cplusplus
}
#endif
#endif /* PS3RECOMP_RSX_METAL_BACKEND_H */
