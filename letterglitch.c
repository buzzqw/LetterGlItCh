/*
 * letterglitch - a bright, neon "letter glitch" screensaver for X11.
 *
 * Inspired by the LetterGlitch effect: a grid of monospace characters that
 * randomly flicker and smoothly fade between a vivid palette of colors.
 *
 * Works as:
 *   - an xfce4-screensaver / xscreensaver hack (draws into $XSCREENSAVER_WINDOW)
 *   - a classic xscreensaver "program" (creates its own fullscreen window)
 *   - a root-window painter (-root)
 *   - a normal preview window (-preview WxH)
 *
 * License: MIT
 */

#define _POSIX_C_SOURCE 200809L

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef HAVE_WAYLAND
#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#endif

#define GLOW_SCALE      0.25          /* glow layer resolution (1/4)          */
#define GLOW_BLUR_RADIUS 3            /* blur radius on the 1/4 layer         */
#define GLOW_BLUR_PASSES 2

#define DEFAULT_COLORS "#07fdd7,#017e6b,#241a38"
#define DEFAULT_CHARS  "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$&*()-_+=/[]{};:<>,0123456789"
#define DEFAULT_BG     "#101010"

#define VERSION "1.5.1"
#define GLOW_EVERY 2                  /* ricalcola l'alone ogni N frame       */

typedef struct {
    float r, g, b;
} Color;

typedef struct {
    unsigned short ci;  /* index into charset */
    unsigned char dirty;/* needs redraw */
    float prog;         /* 0..1 color transition progress */
    float shade;        /* vignette: 1 = full brightness */
    uint32_t drawn_px;  /* colore e carattere attualmente nel buffer */
    unsigned short drawn_ci;
    Color cur;
    Color from;
    Color target;
} Cell;

enum {
    BACKEND_X11 = 0,
    BACKEND_WAYLAND_LAYER = 1,
    BACKEND_WAYLAND_XDG = 2
};

typedef struct {
    /* configuration */
    Color      *palette;
    int         npalette;
    Color       bg;
    const char *charset;
    int         nchars;
    char        font[128];
    double      font_size;
    int         cell_w, cell_h;      /* 0 = auto */
    double      speed_ms;
    double      fade_ms;
    double      density;
    double      fps;
    double      glow;
    int         vignette;
    double      brightness;
    int         smooth;
    unsigned    seed;
    double      duration;
    const char *snapshot;
    int         preview;
    int         root_mode;
    const char *display_name;
    Window      window_id;
    int         verbose;
    int         no_shm;

    /* derived */
    int         cw, ch;
    double      ascent;

    /* font rendering: un solo rendering per glifo, poi blit diretti */
    cairo_font_face_t *face;
    uint32_t   *cps;            /* charset decodificato (codepoint) */
    uint8_t    *atlas;          /* nchars maschere cw*ch */
    int        *ink;            /* per glifo e riga: [inizio, fine) non vuoti */
    uint8_t    *glow_atlas;     /* nchars * 16 fasi, maschere gtw*gth */
    int         gtw, gth;

    /* X11 */
    Display    *dpy;
    int         screen;
    Visual     *visual;
    int         depth;
    Window      win, root;
    int         own_window;
    int         embedded;
    GC          gc;
    cairo_surface_t *surface;   /* client-side image surface */
    uint32_t   *pix;            /* pixel di surface */
    int         pstride;        /* in pixel */
    XImage     *ximage;
    XShmSegmentInfo shminfo;
    int         shm_attached;
    int         use_shm;
    int         have_shm;

    int         width, height;

    /* grid */
    int         cols, rows;
    Cell       *cells;

    /* glow */
    uint32_t   *glow_buf, *blur_tmp; /* dopo update_glow: sfondo + alone */
    int        *xmap;           /* x schermo -> colonna nel livello a 1/4 */
    int        *ymap;           /* y schermo -> offset di riga nel livello */
    uint32_t   *line;           /* una riga dell'alone ingrandita */
    uint32_t   *row_fg;         /* colore del testo per pixel della riga */
    uint8_t    *row_mask;       /* maschere di una riga di pixel */
    int         gw, gh;
    int         glow_age;

    /* righe di celle da inviare al server: colonne [lo, hi) */
    int        *span_lo, *span_hi;

    /* runtime */
    int         running;
    int         dirty;
    size_t      pending_dirty;
    int         glow_stale;
    double      start_time;
    double      next_glitch;
    uint32_t    prng;
    Cursor      blank_cursor;
    unsigned long frames;
    double      last_log;

    /* backend selection */
    int         backend;
    int         want_wayland;   /* 1 = layer if available, 2 = xdg */
    int         all_outputs;
    const char *want_output;
    int         want_output_index;

#ifdef HAVE_WAYLAND
    struct wl_display  *wl_dpy;
    struct wl_registry *wl_registry;
    struct wl_compositor *wl_compositor;
    struct wl_shm      *wl_shm;
    struct wl_output   *wl_output;
    struct wl_output   *wl_outputs[8];
    char                wl_output_names[8][64];
    int                 wl_output_w[8], wl_output_h[8];
    int                 wl_output_count;
    struct wl_seat     *wl_seat;
    struct wl_keyboard *wl_keyboard;
    uint32_t            wl_seat_name;
    uint32_t            wl_seat_ver;
    struct wl_surface  *wl_surface;
    struct wl_buffer   *wl_buffers[2];
    void               *wl_maps[2];
    int                 wl_busy[2];
    size_t              wl_size;
    int                 wl_stride;
    int                 wl_configured;
    int                 wl_need_resize;
    int                 wl_pending_w, wl_pending_h;
    int                 wl_full_damage;
    int                 wl_ndamage;
    struct { int x, y, w, h; } wl_damage[128];
    /* zone non ancora copiate in ciascun buffer di trasporto */
    int                 wl_bfull[2];
    int                 wl_bndamage[2];
    struct { int x, y, w, h; } wl_bdamage[2][128];
    int                 wl_out_w, wl_out_h;
    struct xdg_wm_base *xdg_wm_base;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *xdg_toplevel;
    struct zwlr_layer_shell_v1 *layer_shell;
    struct zwlr_layer_surface_v1 *layer_surface;
#endif
} App;

static void wayland_setup_buffer(App *a);
static void wayland_release_buffer(App *a, int wait);
static void wayland_commit(App *a);
static void wayland_add_damage(App *a, int x, int y, int w, int h);
static void wayland_cleanup(App *a);
static int run_wayland(App *a);
static int run_all_outputs(App *a, int argc, char **argv);

static volatile sig_atomic_t g_quit = 0;

static void on_signal(int sig) {
    (void)sig;
    g_quit = 1;
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static inline uint32_t rnd32(App *a) {
    uint32_t x = a->prng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    a->prng = x;
    return x;
}

static inline double rnd01(App *a) {
    return (double)(rnd32(a) >> 8) / 16777216.0;
}

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline Color color_lerp(Color a, Color b, float t) {
    Color c;
    c.r = a.r + (b.r - a.r) * t;
    c.g = a.g + (b.g - a.g) * t;
    c.b = a.b + (b.b - a.b) * t;
    return c;
}

static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_hex_color(const char *s, Color *out) {
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '#') s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n'))
        n--;
    if (n == 3) {
        int r = hexval(s[0]), g = hexval(s[1]), b = hexval(s[2]);
        if (r < 0 || g < 0 || b < 0) return 0;
        out->r = (float)(r * 17) / 255.0f;
        out->g = (float)(g * 17) / 255.0f;
        out->b = (float)(b * 17) / 255.0f;
        return 1;
    }
    if (n == 6) {
        int r1 = hexval(s[0]), r2 = hexval(s[1]);
        int g1 = hexval(s[2]), g2 = hexval(s[3]);
        int b1 = hexval(s[4]), b2 = hexval(s[5]);
        if (r1 < 0 || r2 < 0 || g1 < 0 || g2 < 0 || b1 < 0 || b2 < 0)
            return 0;
        out->r = (float)(r1 * 16 + r2) / 255.0f;
        out->g = (float)(g1 * 16 + g2) / 255.0f;
        out->b = (float)(b1 * 16 + b2) / 255.0f;
        return 1;
    }
    return 0;
}

static int parse_palette(App *a, const char *s) {
    char *copy = strdup(s);
    if (!copy) return 0;
    free(a->palette);
    a->palette = NULL;
    a->npalette = 0;

    char *save = NULL;
    for (char *tok = strtok_r(copy, ",", &save); tok;
         tok = strtok_r(NULL, ",", &save)) {
        Color c;
        if (!parse_hex_color(tok, &c)) {
            fprintf(stderr, "letterglitch: invalid color '%s'\n", tok);
            free(copy);
            return 0;
        }
        Color *np = realloc(a->palette, sizeof(Color) * (size_t)(a->npalette + 1));
        if (!np) {
            free(copy);
            return 0;
        }
        a->palette = np;
        a->palette[a->npalette++] = c;
    }
    free(copy);
    if (a->npalette == 0) {
        fprintf(stderr, "letterglitch: empty palette\n");
        return 0;
    }
    return 1;
}

/* Decodifica il charset UTF-8; i byte non validi vengono saltati. */
static int decode_charset(App *a) {
    const unsigned char *p = (const unsigned char *)a->charset;
    free(a->cps);
    a->cps = malloc(sizeof(uint32_t) * (strlen(a->charset) + 1));
    a->nchars = 0;
    if (!a->cps) return 0;
    while (*p) {
        uint32_t cp;
        int n;
        if (*p < 0x80)                { cp = *p;        n = 0; }
        else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; n = 1; }
        else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; n = 2; }
        else if ((*p & 0xF8) == 0xF0) { cp = *p & 0x07; n = 3; }
        else { p++; continue; }
        p++;
        while (n > 0 && (*p & 0xC0) == 0x80) {
            cp = (cp << 6) | (*p++ & 0x3F);
            n--;
        }
        if (n == 0 && a->nchars < 4096) a->cps[a->nchars++] = cp;
    }
    return a->nchars > 0;
}

static int utf8_encode(uint32_t cp, char *o) {
    int n = 0;
    if (cp < 0x80) {
        o[n++] = (char)cp;
    } else if (cp < 0x800) {
        o[n++] = (char)(0xC0 | (cp >> 6));
        o[n++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        o[n++] = (char)(0xE0 | (cp >> 12));
        o[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        o[n++] = (char)(0x80 | (cp & 0x3F));
    } else {
        o[n++] = (char)(0xF0 | (cp >> 18));
        o[n++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        o[n++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        o[n++] = (char)(0x80 | (cp & 0x3F));
    }
    o[n] = 0;
    return n;
}

static void usage(const char *argv0, FILE *out) {
    fprintf(out,
"letterglitch %s - X11 screensaver with glitching letters and bright colors.\n"
"\n"
"Usage: %s [options]\n"
"\n"
"Modes:\n"
"  (none)                 fullscreen window, grabs input, exits on first key/mouse\n"
"  -preview [WxH]         resizable preview window (q/Esc to quit)\n"
"  -root                  draw directly on the root window\n"
"  -window ID             draw into the given window (already done by\n"
"                         xfce4-screensaver/xscreensaver via $XSCREENSAVER_WINDOW)\n"
"  -snapshot FILE.png     save one PNG frame and exit (no display required)\n"
"\n"
"Wayland:\n"
"  -wayland               native Wayland output (layer if available, else fullscreen)\n"
"  -wayland-layer         native overlay via wlr-layer-shell\n"
"  -wayland-fullscreen    fullscreen xdg-shell window (any compositor)\n"
"  -output NAME           target a specific Wayland output\n"
"  -output-index N        target the Nth Wayland output\n"
"  -all-outputs           start one layer surface per Wayland output\n"
"  -x11                   force the X11 backend\n"
"\n"
"Appearance:\n"
"  -colors LIST           palette, e.g. \"#07fdd7,#017e6b,#241a38\" (default: tpoe.dev site)\n"
"  -bg COLOR              background color (default %s)\n"
"  -chars STRING          characters to use (default: alphabet + symbols)\n"
"  -font NAME             font (default \"monospace\")\n"
"  -fontsize N            font size in pixels (default 32)\n"
"  -cellw N  -cellh N     cell width/height in pixels (default: automatic)\n"
"  -brightness F          brightness multiplier (default 1.0)\n"
"  -glow F                neon glow 0..1 (default 0 = off; glow uses more CPU)\n"
"  -no-glow               disable the glow\n"
"  -vignette / -no-vignette  darken the edges (default on)\n"
"  -smooth / -no-smooth   smooth color transitions (default on)\n"
"\n"
"Animation:\n"
"  -speed MS              glitch interval in ms (default 33)\n"
"  -density F             fraction of cells that change at each glitch (default 0.05)\n"
"  -fade MS               color transition duration (default 300)\n"
"  -fps N                 maximum frames per second (default 30)\n"
"  -seed N                random seed\n"
"  -duration SEC          exit after SEC seconds (useful for testing)\n"
"\n"
"Other:\n"
"  -display NAME          X display to use\n"
"  -size WxH              window/preview/snapshot size\n"
"  -verbose               debug messages\n"
"  -help                  this help\n"
"  -version               version\n"
"\n"
"Extra-bright palette example:\n"
"  %s -colors \"#07fdd7,#00fff0,#7bffcf,#017e6b,#9b6cff\" -glow 0.6\n",
            VERSION, argv0, DEFAULT_BG, argv0);
}

static int parse_double(const char *s, double *out) {
    char *end = NULL;
    errno = 0;
    double v = strtod(s, &end);
    if (errno || end == s) return 0;
    *out = v;
    return 1;
}

static int parse_size(const char *s, int *w, int *h) {
    int a = 0, b = 0;
    char extra = 0;
    if (sscanf(s, "%dx%d%c", &a, &b, &extra) == 2 && a > 0 && b > 0) {
        *w = a;
        *h = b;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* geometry / grid                                                     */
/* ------------------------------------------------------------------ */

static void measure_font(App *a) {
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 32, 32);
    cairo_t *cr = cairo_create(s);
    cairo_select_font_face(cr, a->font, CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, a->font_size);

    cairo_font_extents_t fe;
    cairo_font_extents(cr, &fe);
    a->ascent = fe.ascent;

    cairo_text_extents_t te;
    cairo_text_extents(cr, "M", &te);

    a->cw = a->cell_w > 0 ? a->cell_w : (int)ceil(te.x_advance);
    a->ch = a->cell_h > 0 ? a->cell_h : (int)ceil(a->font_size * 1.25);
    if (a->cw < 1) a->cw = 1;
    if (a->ch < 1) a->ch = 1;

    cairo_destroy(cr);
    cairo_surface_destroy(s);
}

/* Disegna il carattere i in una maschera 8 bit w*h. */
static void render_mask(App *a, int i, uint8_t *dst, int w, int h,
                        double size, double x, double y) {
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_A8, w, h);
    cairo_t *cr = cairo_create(s);
    char buf[8];
    utf8_encode(a->cps[i], buf);
    cairo_set_font_face(cr, a->face);
    cairo_set_font_size(cr, size);
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, buf);
    cairo_destroy(cr);
    cairo_surface_flush(s);
    const uint8_t *src = cairo_image_surface_get_data(s);
    int stride = cairo_image_surface_get_stride(s);
    if (src)
        for (int r = 0; r < h; r++)
            memcpy(dst + (size_t)r * w, src + (size_t)r * stride, (size_t)w);
    cairo_surface_destroy(s);
}

static void *xalloc(size_t n) {
    void *p = calloc(n ? n : 1, 1);
    if (!p) {
        fprintf(stderr, "letterglitch: out of memory\n");
        exit(1);
    }
    return p;
}

static void setup_fonts(App *a) {
    a->face = cairo_toy_font_face_create(a->font, CAIRO_FONT_SLANT_NORMAL,
                                         CAIRO_FONT_WEIGHT_NORMAL);
    size_t cell = (size_t)a->cw * a->ch;
    a->atlas = xalloc(cell * a->nchars);
    for (int i = 0; i < a->nchars; i++)
        render_mask(a, i, a->atlas + cell * i, a->cw, a->ch,
                    a->font_size, 0, a->ascent);

    a->ink = xalloc(sizeof(int) * 2 * (size_t)a->nchars * a->ch);
    for (size_t row = 0; row < (size_t)a->nchars * a->ch; row++) {
        const uint8_t *m = a->atlas + row * a->cw;
        int lo = 0, hi = a->cw;
        while (hi > 0 && !m[hi - 1]) hi--;
        while (lo < hi && !m[lo]) lo++;
        a->ink[2 * row] = lo;
        a->ink[2 * row + 1] = hi;
    }

    if (a->glow <= 0.0) return;

    /* a 1/4 di scala le celle cadono su frazioni di pixel: 4x4 fasi */
    a->gtw = (int)ceil(a->cw * GLOW_SCALE) + 1;
    a->gth = (int)ceil(a->ch * GLOW_SCALE) + 1;
    size_t tile = (size_t)a->gtw * a->gth;
    a->glow_atlas = xalloc(tile * 16 * a->nchars);
    for (int i = 0; i < a->nchars; i++)
        for (int ph = 0; ph < 16; ph++)
            render_mask(a, i, a->glow_atlas + tile * (16 * (size_t)i + ph),
                        a->gtw, a->gth, a->font_size * GLOW_SCALE,
                        (ph % 4) * 0.25,
                        a->ascent * GLOW_SCALE + (ph / 4) * 0.25);
}

static void build_grid(App *a) {
    free(a->cells);
    a->cells = NULL;

    a->cols = (a->width + a->cw - 1) / a->cw;
    a->rows = (a->height + a->ch - 1) / a->ch;
    if (a->cols < 1) a->cols = 1;
    if (a->rows < 1) a->rows = 1;

    size_t n = (size_t)a->cols * (size_t)a->rows;
    a->cells = calloc(n, sizeof(Cell));
    if (!a->cells) {
        fprintf(stderr, "letterglitch: out of memory\n");
        exit(1);
    }

    double cx = a->width * 0.5;
    double cy = a->height * 0.5;
    double maxr = sqrt(cx * cx + cy * cy);

    for (int r = 0; r < a->rows; r++) {
        for (int c = 0; c < a->cols; c++) {
            Cell *cell = &a->cells[(size_t)r * a->cols + c];
            cell->ci = (unsigned short)(rnd32(a) % (uint32_t)a->nchars);
            cell->dirty = 1;
            Color col = a->palette[rnd32(a) % (uint32_t)a->npalette];
            cell->cur = cell->from = cell->target = col;
            cell->prog = 1.0f;

            if (a->vignette) {
                double dx = (c + 0.5) * a->cw - cx;
                double dy = (r + 0.5) * a->ch - cy;
                double rr = maxr > 0.0
                    ? sqrt(dx * dx + dy * dy) / maxr : 0.0;
                double t = (rr - 0.6) / 0.4;
                if (t < 0.0) t = 0.0;
                if (t > 1.0) t = 1.0;
                cell->shade = (float)(1.0 - t);
            } else {
                cell->shade = 1.0f;
            }
        }
    }
    a->pending_dirty = n;

    free(a->span_lo);
    free(a->span_hi);
    a->span_lo = xalloc(sizeof(int) * a->rows);
    a->span_hi = xalloc(sizeof(int) * a->rows);
    free(a->row_fg);
    free(a->row_mask);
    a->row_fg = xalloc(sizeof(uint32_t) * (size_t)a->cols * a->cw);
    a->row_mask = xalloc((size_t)a->cols * a->cw);
}

static void alloc_glow(App *a) {
    free(a->glow_buf);
    free(a->blur_tmp);
    free(a->xmap);
    free(a->ymap);
    free(a->line);
    a->glow_buf = a->blur_tmp = a->line = NULL;
    a->xmap = a->ymap = NULL;

    if (a->glow <= 0.0) return;

    a->gw = (int)(a->width * GLOW_SCALE + 0.5);
    a->gh = (int)(a->height * GLOW_SCALE + 0.5);
    if (a->gw < 1) a->gw = 1;
    if (a->gh < 1) a->gh = 1;

    size_t small = sizeof(uint32_t) * (size_t)a->gw * a->gh;
    a->glow_buf = xalloc(small);
    a->blur_tmp = xalloc(small);
    /* ingrandimento nearest: precalcola la corrispondenza dei pixel */
    a->xmap = xalloc(sizeof(int) * (size_t)a->width);
    a->ymap = xalloc(sizeof(int) * (size_t)a->height);
    for (int x = 0; x < a->width; x++)
        a->xmap[x] = (int)((int64_t)x * a->gw / a->width);
    for (int y = 0; y < a->height; y++)
        a->ymap[y] = (int)((int64_t)y * a->gh / a->height) * a->gw;
    a->line = xalloc(sizeof(uint32_t) * (size_t)a->width);
}

/* ------------------------------------------------------------------ */
/* rendering                                                           */
/* ------------------------------------------------------------------ */

static inline uint32_t pack(float r, float g, float b) {
    return 0xFF000000u |
           ((uint32_t)(r * 255.0f + 0.5f) << 16) |
           ((uint32_t)(g * 255.0f + 0.5f) << 8) |
            (uint32_t)(b * 255.0f + 0.5f);
}

/* Colore del testo: sfuma verso lo sfondo vicino ai bordi. */
static inline uint32_t cell_pixel(const App *a, const Cell *cell) {
    float s = cell->shade, br = (float)a->brightness;
    return pack(
        clampf(cell->cur.r * br, 0.0f, 1.0f) * s + a->bg.r * (1.0f - s),
        clampf(cell->cur.g * br, 0.0f, 1.0f) * s + a->bg.g * (1.0f - s),
        clampf(cell->cur.b * br, 0.0f, 1.0f) * s + a->bg.b * (1.0f - s));
}

/* d + (s - d) * m / 255, su due canali per volta.
 * Esatto anche agli estremi: m = 0 da' d, m = 255 da' s. */
static inline uint32_t blend(uint32_t d, uint32_t s, uint32_t m) {
    uint32_t n = 255 - m;
    uint32_t rb = (s & 0xFF00FFu) * m + (d & 0xFF00FFu) * n + 0x800080u;
    uint32_t g  = (s & 0x00FF00u) * m + (d & 0x00FF00u) * n + 0x008000u;
    rb = ((rb + ((rb >> 8) & 0xFF00FFu)) >> 8) & 0xFF00FFu;
    g  = ((g  + ((g  >> 8) & 0x00FF00u)) >> 8) & 0x00FF00u;
    return 0xFF000000u | rb | g;
}

/* blend() su una riga intera, un byte per volta con aritmetica a 16 bit:
 * stesso risultato esatto, ma il compilatore lo vettorizza (pmullw).
 * Lo sfondo e' d[] oppure, se d == NULL, il colore uniforme bg. */
static inline void blend_row(uint32_t *restrict out, const uint32_t *restrict d,
                             uint32_t bg, uint32_t fg,
                             const uint8_t *restrict m, int w) {
    uint8_t *o = (uint8_t *)out;
    uint8_t f[4], b[4];
    memcpy(f, &fg, 4);
    memcpy(b, &bg, 4);
    if (d) {
        const uint8_t *db = (const uint8_t *)d;
        for (int x = 0; x < w; x++) {
            uint16_t mm = m[x], nn = (uint16_t)(255 - mm);
            for (int k = 0; k < 4; k++) {
                uint16_t t = (uint16_t)(db[4 * x + k] * nn + f[k] * mm + 128);
                o[4 * x + k] = (uint8_t)((t + (t >> 8)) >> 8);
            }
        }
    } else {
        for (int x = 0; x < w; x++) {
            uint16_t mm = m[x], nn = (uint16_t)(255 - mm);
            for (int k = 0; k < 4; k++) {
                uint16_t t = (uint16_t)(b[k] * nn + f[k] * mm + 128);
                o[4 * x + k] = (uint8_t)((t + (t >> 8)) >> 8);
            }
        }
    }
}

/* Come blend_row ma con colore del testo per pixel. */
static void blend_row_fg(uint32_t *restrict out, const uint32_t *restrict d,
                         const uint32_t *restrict fg,
                         const uint8_t *restrict m, int w) {
    uint8_t *o = (uint8_t *)out;
    const uint8_t *db = (const uint8_t *)d, *fb = (const uint8_t *)fg;
    for (int x = 0; x < w; x++) {
        uint16_t mm = m[x], nn = (uint16_t)(255 - mm);
        for (int k = 0; k < 4; k++) {
            uint16_t t = (uint16_t)(db[4 * x + k] * nn +
                                    fb[4 * x + k] * mm + 128);
            o[4 * x + k] = (uint8_t)((t + (t >> 8)) >> 8);
        }
    }
}

static inline uint32_t add_sat(uint32_t x, uint32_t y) {
    uint32_t rb = (x & 0xFF00FFu) + (y & 0xFF00FFu);
    uint32_t g  = (x & 0x00FF00u) + (y & 0x00FF00u);
    rb |= ((rb >> 8) & 0x010001u) * 0xFFu;
    g  |= ((g >> 8) & 0x000100u) * 0xFFu;
    return 0xFF000000u | (rb & 0xFF00FFu) | (g & 0x00FF00u);
}

/* Scrive una cella nel buffer: sfondo (o alone) piu' glifo. */
static void blit_cell(App *a, int c, int r) {
    Cell *cell = &a->cells[(size_t)r * a->cols + c];
    uint32_t fg = cell_pixel(a, cell);
    uint32_t bg = pack(a->bg.r, a->bg.g, a->bg.b);
    int x0 = c * a->cw, y0 = r * a->ch;
    int w = a->width - x0 < a->cw ? a->width - x0 : a->cw;
    int h = a->height - y0 < a->ch ? a->height - y0 : a->ch;
    const uint8_t *mask = a->atlas + (size_t)cell->ci * a->cw * a->ch;

    if (a->glow_buf) {
        /* l'alone si legge direttamente dal livello a 1/4 */
        const int *xm = a->xmap + x0;
        for (int y = 0; y < h; y++) {
            uint32_t *restrict out = a->pix + (size_t)(y0 + y) * a->pstride + x0;
            const uint8_t *m = mask + (size_t)y * a->cw;
            const uint32_t *g = a->glow_buf + a->ymap[y0 + y];
            for (int x = 0; x < w; x++)
                out[x] = blend(g[xm[x]], fg, m[x]);
        }
    } else {
        const int *ink = a->ink + 2 * (size_t)cell->ci * a->ch;
        for (int y = 0; y < h; y++) {
            uint32_t *restrict out = a->pix + (size_t)(y0 + y) * a->pstride + x0;
            const uint8_t *m = mask + (size_t)y * a->cw;
            int lo = ink[2 * y], hi = ink[2 * y + 1] < w ? ink[2 * y + 1] : w;
            if (lo > hi) lo = hi;
            for (int x = 0; x < lo; x++) out[x] = bg;
            blend_row(out + lo, NULL, bg, fg, m + lo, hi - lo);
            for (int x = hi; x < w; x++) out[x] = bg;
        }
    }
    cell->dirty = 0;
    cell->drawn_px = fg;
    cell->drawn_ci = cell->ci;
}

/* Box blur orizzontale sui 3 canali, bordi ripetuti. */
static void blur_h(const uint32_t *src, uint32_t *dst, int w, int h) {
    const uint32_t r = GLOW_BLUR_RADIUS;
    const uint32_t inv = 65536u / (2 * r + 1) + 1;
    for (int y = 0; y < h; y++) {
        const uint32_t *in = src + (size_t)y * w;
        uint32_t *out = dst + (size_t)y * w;
        uint32_t sr = 0, sg = 0, sb = 0;
        for (int k = -(int)r; k <= (int)r; k++) {
            uint32_t p = in[clampi(k, 0, w - 1)];
            sr += (p >> 16) & 255; sg += (p >> 8) & 255; sb += p & 255;
        }
        for (int x = 0; x < w; x++) {
            out[x] = ((sr * inv >> 16) << 16) | ((sg * inv >> 16) << 8) |
                     (sb * inv >> 16);
            uint32_t pa = in[clampi(x - (int)r, 0, w - 1)];
            uint32_t pb = in[clampi(x + (int)r + 1, 0, w - 1)];
            sr += ((pb >> 16) & 255) - ((pa >> 16) & 255);
            sg += ((pb >> 8) & 255) - ((pa >> 8) & 255);
            sb += (pb & 255) - (pa & 255);
        }
    }
}

/* Box blur verticale, riga per riga (amico della cache e vettorizzabile). */
static void blur_v(const uint32_t *src, uint32_t *dst, int w, int h) {
    const int r = GLOW_BLUR_RADIUS;
    const uint32_t inv = 65536u / (2 * r + 1) + 1;
    uint16_t sum[(size_t)w * 4];
    memset(sum, 0, sizeof(sum));

    for (int k = -r; k <= r; k++) {
        const uint8_t *p =
            (const uint8_t *)(src + (size_t)clampi(k, 0, h - 1) * w);
        for (int i = 0; i < w * 4; i++) sum[i] += p[i];
    }
    for (int y = 0; y < h; y++) {
        uint8_t *out = (uint8_t *)(dst + (size_t)y * w);
        const uint8_t *pa =
            (const uint8_t *)(src + (size_t)clampi(y - r, 0, h - 1) * w);
        const uint8_t *pb =
            (const uint8_t *)(src + (size_t)clampi(y + r + 1, 0, h - 1) * w);
        for (int i = 0; i < w * 4; i++) {
            out[i] = (uint8_t)(sum[i] * inv >> 16);
            sum[i] = (uint16_t)(sum[i] + pb[i] - pa[i]);
        }
    }
}

/* Ricalcola l'alone a 1/4 in a->glow_buf, gia' sommato allo sfondo. */
static void update_glow(App *a) {
    memset(a->glow_buf, 0, sizeof(uint32_t) * (size_t)a->gw * a->gh);
    float br = (float)a->brightness, strength = (float)a->glow;
    int qw = a->cw, qh = a->ch;   /* posizione cella in quarti di pixel */

    for (int r = 0; r < a->rows; r++) {
        int y0 = r * qh / 4, py = r * qh % 4;
        for (int c = 0; c < a->cols; c++) {
            const Cell *cell = &a->cells[(size_t)r * a->cols + c];
            float k = cell->shade * strength;
            if (k <= 0.0f) continue;
            uint32_t fg = pack(clampf(cell->cur.r * br, 0.0f, 1.0f) * k,
                               clampf(cell->cur.g * br, 0.0f, 1.0f) * k,
                               clampf(cell->cur.b * br, 0.0f, 1.0f) * k);
            int x0 = c * qw / 4, px = c * qw % 4;
            const uint8_t *m = a->glow_atlas +
                (size_t)a->gtw * a->gth * (16 * (size_t)cell->ci + py * 4 + px);
            for (int y = 0; y < a->gth && y0 + y < a->gh; y++) {
                uint32_t *out = a->glow_buf + (size_t)(y0 + y) * a->gw + x0;
                for (int x = 0; x < a->gtw && x0 + x < a->gw; x++) {
                    uint32_t v = m[(size_t)y * a->gtw + x];
                    if (v) out[x] = blend(out[x], fg, v);
                }
            }
        }
    }

    for (int i = 0; i < GLOW_BLUR_PASSES; i++) {
        blur_h(a->glow_buf, a->blur_tmp, a->gw, a->gh);
        blur_v(a->blur_tmp, a->glow_buf, a->gw, a->gh);
    }

    /* lo sfondo si somma una volta sola, sul livello piccolo */
    uint32_t bg = pack(a->bg.r, a->bg.g, a->bg.b);
    size_t n = (size_t)a->gw * a->gh;
    for (size_t i = 0; i < n; i++)
        a->glow_buf[i] = add_sat(bg, a->glow_buf[i]);
}

static void put_rect(App *a, int x, int y, int w, int h) {
    if (x + w > a->width) w = a->width - x;
    if (y + h > a->height) h = a->height - y;
    if (w <= 0 || h <= 0) return;

    if (a->backend != BACKEND_X11) {
        wayland_add_damage(a, x, y, w, h);
        return;
    }

    if (a->use_shm)
        XShmPutImage(a->dpy, a->win, a->gc, a->ximage, x, y, x, y,
                     (unsigned)w, (unsigned)h, False);
    else
        XPutImage(a->dpy, a->win, a->gc, a->ximage, x, y, x, y,
                  (unsigned)w, (unsigned)h);
}

static void finish_present(App *a) {
    if (a->backend != BACKEND_X11) {
        wayland_commit(a);
        return;
    }
    if (a->use_shm)
        XSync(a->dpy, False);
    else
        XFlush(a->dpy);
}

/* Ridisegno completo con alone, per righe di pixel: ogni riga dell'alone
 * si ingrandisce una volta in a->line, le maschere delle celle si
 * affiancano in a->row_mask e la riga si fonde in un solo passaggio
 * lungo (vettorizzabile) invece che a pezzetti di una cella. */
static void paint_glow_rows(App *a) {
    size_t cell = (size_t)a->cw * a->ch;
    for (int r = 0; r < a->rows; r++) {
        Cell *row = &a->cells[(size_t)r * a->cols];
        for (int c = 0; c < a->cols; c++) {
            uint32_t fg = cell_pixel(a, &row[c]);
            uint32_t *f = a->row_fg + (size_t)c * a->cw;
            for (int x = 0; x < a->cw; x++) f[x] = fg;
            row[c].drawn_px = fg;
            row[c].drawn_ci = row[c].ci;
            row[c].dirty = 0;
        }
        int y0 = r * a->ch;
        int h = a->height - y0 < a->ch ? a->height - y0 : a->ch;
        for (int y = 0; y < h; y++) {
            const uint32_t *g = a->glow_buf + a->ymap[y0 + y];
            if (y == 0 || a->ymap[y0 + y] != a->ymap[y0 + y - 1])
                for (int x = 0; x < a->width; x++)
                    a->line[x] = g[a->xmap[x]];
            for (int c = 0; c < a->cols; c++)
                memcpy(a->row_mask + (size_t)c * a->cw,
                       a->atlas + cell * row[c].ci + (size_t)y * a->cw,
                       (size_t)a->cw);
            blend_row_fg(a->pix + (size_t)(y0 + y) * a->pstride, a->line,
                         a->row_fg, a->row_mask, a->width);
        }
    }
}

static void paint_all(App *a) {
    if (a->glow_buf) {
        update_glow(a);
        paint_glow_rows(a);
    } else {
        for (int r = 0; r < a->rows; r++)
            for (int c = 0; c < a->cols; c++)
                blit_cell(a, c, r);
    }
    a->pending_dirty = 0;
    a->glow_stale = 0;
    a->glow_age = 0;
}

static void render_full(App *a) {
    if (!a->pix) return;
    paint_all(a);
    a->dirty = 0;
    put_rect(a, 0, 0, a->width, a->height);
    finish_present(a);
}

/* Redraw only the cells whose colour/character changed. */
static int draw_dirty_cells(App *a) {
    if (!a->pix) return 0;
    int drawn = 0;

    for (int r = 0; r < a->rows; r++) {
        int lo = a->cols, hi = 0;
        for (int c = 0; c < a->cols; c++) {
            Cell *cell = &a->cells[(size_t)r * a->cols + c];
            if (!cell->dirty) continue;
            /* niente da fare se a video non cambierebbe nulla */
            if (cell->drawn_ci == cell->ci &&
                cell->drawn_px == cell_pixel(a, cell)) {
                cell->dirty = 0;
                continue;
            }
            blit_cell(a, c, r);
            if (c < lo) lo = c;
            hi = c + 1;
            drawn++;
        }
        a->span_lo[r] = lo;
        a->span_hi[r] = hi;
    }
    a->pending_dirty = 0;
    return drawn;
}

/* Invia solo le fasce modificate, unendo le righe con la stessa estensione. */
static void present_dirty(App *a) {
    for (int r = 0; r < a->rows;) {
        int lo = a->span_lo[r], hi = a->span_hi[r], n = 1;
        if (hi <= lo) { r++; continue; }
        while (r + n < a->rows && a->span_lo[r + n] == lo &&
               a->span_hi[r + n] == hi)
            n++;
        put_rect(a, lo * a->cw, r * a->ch, (hi - lo) * a->cw, n * a->ch);
        r += n;
    }
    finish_present(a);
}

/* ------------------------------------------------------------------ */
/* animation                                                           */
/* ------------------------------------------------------------------ */

static void do_glitch(App *a) {
    size_t n = (size_t)a->cols * (size_t)a->rows;
    if (n == 0) return;

    int changes = (int)((double)n * a->density);
    if (changes < 1) changes = 1;

    for (int i = 0; i < changes; i++) {
        size_t idx = rnd32(a) % n;
        Cell *cell = &a->cells[idx];
        cell->ci = (unsigned short)(rnd32(a) % (uint32_t)a->nchars);
        if (!cell->dirty) {
            cell->dirty = 1;
            a->pending_dirty++;
        }
        cell->from = cell->cur;
        cell->target = a->palette[rnd32(a) % (uint32_t)a->npalette];
        if (a->smooth) {
            cell->prog = 0.0f;
        } else {
            cell->cur = cell->target;
            cell->prog = 1.0f;
        }
    }
}

static int update_colors(App *a) {
    if (!a->smooth || a->fade_ms <= 0.0) return 0;

    float step = (float)(1.0 / (a->fade_ms / 1000.0 * a->fps));
    if (step <= 0.0f || step > 1.0f) step = 1.0f;

    int animating = 0;
    size_t n = (size_t)a->cols * (size_t)a->rows;
    for (size_t i = 0; i < n; i++) {
        Cell *cell = &a->cells[i];
        if (cell->prog < 1.0f) {
            cell->prog += step;
            if (cell->prog > 1.0f) cell->prog = 1.0f;
            cell->cur = color_lerp(cell->from, cell->target, cell->prog);
            if (!cell->dirty) {
                cell->dirty = 1;
                a->pending_dirty++;
            }
            animating = 1;
        }
    }
    return animating;
}

/* ------------------------------------------------------------------ */
/* X11 plumbing                                                        */
/* ------------------------------------------------------------------ */

static void release_buffer(App *a) {
    if (a->backend != BACKEND_X11) {
        wayland_release_buffer(a, 1);
        return;
    }
    a->pix = NULL;
    if (a->surface) {
        cairo_surface_destroy(a->surface);
        a->surface = NULL;
    }
    if (a->ximage) {
        a->ximage->data = NULL;   /* memory is owned by shm / cairo */
        XDestroyImage(a->ximage);
        a->ximage = NULL;
    }
    if (a->shm_attached) {
        XShmDetach(a->dpy, &a->shminfo);
        XSync(a->dpy, False);
        if (a->shminfo.shmaddr)
            shmdt(a->shminfo.shmaddr);
        a->shm_attached = 0;
    }
    a->use_shm = 0;
}

static int g_shm_error = 0;

static int on_shm_error(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    g_shm_error = 1;
    return 0;
}

/* XShmAttach fallisce in modo asincrono (es. display remoto). */
static int try_shm_attach(App *a) {
    XSync(a->dpy, False);
    g_shm_error = 0;
    int (*old)(Display *, XErrorEvent *) = XSetErrorHandler(on_shm_error);
    Status ok = XShmAttach(a->dpy, &a->shminfo);
    XSync(a->dpy, False);
    XSetErrorHandler(old);
    return ok && !g_shm_error;
}

static void setup_buffer(App *a) {
    release_buffer(a);
    if (a->width < 1 || a->height < 1) return;

    if (a->backend != BACKEND_X11) {
        wayland_setup_buffer(a);
        return;
    }

    cairo_format_t fmt = (a->depth == 32) ? CAIRO_FORMAT_ARGB32
                                          : CAIRO_FORMAT_RGB24;

    if (a->have_shm) {
        memset(&a->shminfo, 0, sizeof(a->shminfo));
        a->ximage = XShmCreateImage(a->dpy, a->visual, a->depth, ZPixmap,
                                    NULL, &a->shminfo,
                                    (unsigned)a->width, (unsigned)a->height);
        if (a->ximage) {
            size_t bytes = (size_t)a->ximage->bytes_per_line *
                           (size_t)a->height;
            a->shminfo.shmid = shmget(IPC_PRIVATE, bytes, IPC_CREAT | 0600);
            void *addr = (void *)-1;
            if (a->shminfo.shmid >= 0)
                addr = shmat(a->shminfo.shmid, NULL, 0);

            if (a->shminfo.shmid >= 0 && addr != (void *)-1) {
                a->shminfo.shmaddr = a->ximage->data = (char *)addr;
                a->shminfo.readOnly = False;
                if (try_shm_attach(a)) {
                    a->shm_attached = 1;
                    a->use_shm = 1;
                } else {
                    shmdt(addr);
                }
                shmctl(a->shminfo.shmid, IPC_RMID, NULL);
            }
            if (!a->use_shm) {
                a->ximage->data = NULL;
                XDestroyImage(a->ximage);
                a->ximage = NULL;
            }
        }
    }

    if (a->use_shm) {
        a->surface = cairo_image_surface_create_for_data(
            (unsigned char *)a->ximage->data, fmt,
            a->width, a->height, a->ximage->bytes_per_line);
    } else {
        a->surface = cairo_image_surface_create(fmt, a->width, a->height);
        unsigned char *data = cairo_image_surface_get_data(a->surface);
        int stride = cairo_image_surface_get_stride(a->surface);
        a->ximage = XCreateImage(a->dpy, a->visual, a->depth, ZPixmap, 0,
                                 (char *)data, (unsigned)a->width,
                                 (unsigned)a->height, 32, stride);
        a->use_shm = 0;
    }
    a->pix = (uint32_t *)cairo_image_surface_get_data(a->surface);
    a->pstride = cairo_image_surface_get_stride(a->surface) / 4;
}

static void resize(App *a, int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (w == a->width && h == a->height && a->cells) return;

    a->width = w;
    a->height = h;
    setup_buffer(a);
    alloc_glow(a);
    build_grid(a);
    a->dirty = 1;
}

static void handle_event(App *a, XEvent *e) {
    switch (e->type) {
    case Expose:
        if (e->xexpose.count == 0) a->dirty = 1;
        break;

    case ConfigureNotify:
        if (e->xconfigure.width != a->width ||
            e->xconfigure.height != a->height)
            resize(a, e->xconfigure.width, e->xconfigure.height);
        break;

    case MapNotify:
        a->dirty = 1;
        break;

    case DestroyNotify:
        a->running = 0;
        break;

    case KeyPress: {
        if (a->preview) {
            KeySym ks = XLookupKeysym(&e->xkey, 0);
            if (ks == XK_Escape || ks == XK_q || ks == XK_Q)
                a->running = 0;
        } else {
            a->running = 0;
        }
        break;
    }

    case ButtonPress:
        if (!a->preview) a->running = 0;
        break;

    case MotionNotify:
        if (!a->preview) a->running = 0;
        break;

    case ClientMessage:
        if ((Atom)e->xclient.data.l[0] ==
            XInternAtom(a->dpy, "WM_DELETE_WINDOW", False))
            a->running = 0;
        break;

    case MappingNotify:
        XRefreshKeyboardMapping(&e->xmapping);
        break;

    default:
        break;
    }
}

static int open_display(App *a) {
    a->dpy = XOpenDisplay(a->display_name);
    if (!a->dpy) {
        fprintf(stderr, "letterglitch: cannot open display '%s'\n",
                a->display_name ? a->display_name : getenv("DISPLAY"));
        return 0;
    }
    a->screen = DefaultScreen(a->dpy);
    a->root = RootWindow(a->dpy, a->screen);
    a->visual = DefaultVisual(a->dpy, a->screen);
    a->depth = DefaultDepth(a->dpy, a->screen);
    a->have_shm = (!a->no_shm && XShmQueryExtension(a->dpy)) ? 1 : 0;
    return 1;
}

static int create_own_window(App *a) {
    int w = a->width;
    int h = a->height;

    XSetWindowAttributes swa;
    memset(&swa, 0, sizeof(swa));

    XColor xc;
    memset(&xc, 0, sizeof(xc));
    xc.red = (unsigned short)(a->bg.r * 65535.0f);
    xc.green = (unsigned short)(a->bg.g * 65535.0f);
    xc.blue = (unsigned short)(a->bg.b * 65535.0f);
    xc.flags = DoRed | DoGreen | DoBlue;
    if (XAllocColor(a->dpy, DefaultColormap(a->dpy, a->screen), &xc))
        swa.background_pixel = xc.pixel;
    else
        swa.background_pixel = BlackPixel(a->dpy, a->screen);

    swa.override_redirect = a->preview ? False : True;
    swa.event_mask = ExposureMask | StructureNotifyMask | KeyPressMask;
    if (!a->preview)
        swa.event_mask |= ButtonPressMask | PointerMotionMask;

    a->win = XCreateWindow(a->dpy, a->root, 0, 0,
                           (unsigned)w, (unsigned)h, 0,
                           CopyFromParent, InputOutput, CopyFromParent,
                           CWOverrideRedirect | CWBackPixel | CWEventMask, &swa);
    if (a->win == None) {
        fprintf(stderr, "letterglitch: cannot create window\n");
        return 0;
    }

    XStoreName(a->dpy, a->win,
               a->preview ? "letterglitch - preview" : "letterglitch");
    XClassHint ch;
    ch.res_name = (char *)"letterglitch";
    ch.res_class = (char *)"LetterGlitch";
    XSetClassHint(a->dpy, a->win, &ch);

    if (a->preview) {
        Atom wm_delete = XInternAtom(a->dpy, "WM_DELETE_WINDOW", False);
        XSetWMProtocols(a->dpy, a->win, &wm_delete, 1);
    }

    XMapRaised(a->dpy, a->win);
    XFlush(a->dpy);

    if (!a->preview) {
        static const char blank_bits[8] = { 0 };
        Pixmap bm = XCreateBitmapFromData(a->dpy, a->win, blank_bits, 8, 8);
        if (bm != None) {
            XColor dummy;
            memset(&dummy, 0, sizeof(dummy));
            a->blank_cursor = XCreatePixmapCursor(a->dpy, bm, bm, &dummy,
                                                  &dummy, 0, 0);
            XFreePixmap(a->dpy, bm);
        }
        if (a->blank_cursor != None)
            XDefineCursor(a->dpy, a->win, a->blank_cursor);

        XGrabKeyboard(a->dpy, a->win, True, GrabModeAsync, GrabModeAsync,
                      CurrentTime);
        XGrabPointer(a->dpy, a->win, True,
                     ButtonPressMask | PointerMotionMask,
                     GrabModeAsync, GrabModeAsync, None,
                     a->blank_cursor, CurrentTime);
        XSetInputFocus(a->dpy, a->win, RevertToPointerRoot, CurrentTime);
    }

    a->own_window = 1;
    return 1;
}

static int use_existing_window(App *a, Window win, int embedded) {
    XWindowAttributes wa;
    if (!XGetWindowAttributes(a->dpy, win, &wa)) {
        fprintf(stderr, "letterglitch: window 0x%lx does not exist\n",
                (unsigned long)win);
        return 0;
    }
    a->win = win;
    a->visual = wa.visual;
    a->depth = wa.depth;
    a->width = wa.width;
    a->height = wa.height;
    a->own_window = 0;
    a->embedded = embedded;

    XSelectInput(a->dpy, win, ExposureMask | StructureNotifyMask);
    return 1;
}

static int use_root_window(App *a) {
    a->win = a->root;
    a->width = DisplayWidth(a->dpy, a->screen);
    a->height = DisplayHeight(a->dpy, a->screen);
    a->own_window = 0;
    a->embedded = 1;
    XSelectInput(a->dpy, a->win, ExposureMask | StructureNotifyMask);
    return 1;
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

static void cleanup(App *a) {
    if (a->backend != BACKEND_X11) {
        wayland_cleanup(a);
    } else if (a->dpy) {
        release_buffer(a);
    } else if (a->surface) {
        cairo_surface_destroy(a->surface);
    }
    if (a->dpy) {
        if (a->gc) XFreeGC(a->dpy, a->gc);
        if (a->own_window && a->win) {
            XUngrabKeyboard(a->dpy, CurrentTime);
            XUngrabPointer(a->dpy, CurrentTime);
            XDestroyWindow(a->dpy, a->win);
        }
        if (a->blank_cursor != None)
            XFreeCursor(a->dpy, a->blank_cursor);
        XCloseDisplay(a->dpy);
    }

    free(a->cells);
    free(a->span_lo);
    free(a->span_hi);
    free(a->glow_buf);
    free(a->blur_tmp);
    free(a->xmap);
    free(a->ymap);
    free(a->line);
    free(a->row_fg);
    free(a->row_mask);
    if (a->face) cairo_font_face_destroy(a->face);
    free(a->atlas);
    free(a->ink);
    free(a->glow_atlas);
    free(a->cps);
    free(a->palette);
}

#ifdef HAVE_WAYLAND
/* ------------------------------------------------------------------ */
/* Wayland plumbing                                                    */
/* ------------------------------------------------------------------ */

#define MIN2(a, b) ((a) < (b) ? (a) : (b))

static void wl_buffer_release_cb(void *data, struct wl_buffer *buffer) {
    App *a = data;
    for (int i = 0; i < 2; i++)
        if (a->wl_buffers[i] == buffer)
            a->wl_busy[i] = 0;
}

static const struct wl_buffer_listener wl_buffer_listener = {
    .release = wl_buffer_release_cb
};

static const struct wl_output_listener wl_output_listener;

static void wl_registry_global(void *data, struct wl_registry *registry,
                               uint32_t name, const char *interface,
                               uint32_t version) {
    App *a = data;

    if (!strcmp(interface, wl_compositor_interface.name))
        a->wl_compositor = wl_registry_bind(registry, name,
                                            &wl_compositor_interface,
                                            MIN2(version, 4u));
    else if (!strcmp(interface, wl_shm_interface.name))
        a->wl_shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    else if (!strcmp(interface, wl_output_interface.name)) {
        if (a->wl_output_count < (int)(sizeof(a->wl_outputs) /
                                       sizeof(a->wl_outputs[0]))) {
            struct wl_output *out = wl_registry_bind(
                registry, name, &wl_output_interface, MIN2(version, 4u));
            if (out) {
                int idx = a->wl_output_count++;
                a->wl_outputs[idx] = out;
                a->wl_output_names[idx][0] = 0;
                wl_output_add_listener(out, &wl_output_listener, a);
            }
        }
    } else if (!strcmp(interface, wl_seat_interface.name) &&
               !a->wl_seat_name) {
        a->wl_seat_name = name;
        a->wl_seat_ver = MIN2(version, 5u);
    } else if (!strcmp(interface, xdg_wm_base_interface.name) &&
               !a->xdg_wm_base) {
        a->xdg_wm_base = wl_registry_bind(registry, name,
                                          &xdg_wm_base_interface,
                                          MIN2(version, 2u));
    } else if (!strcmp(interface, zwlr_layer_shell_v1_interface.name) &&
               !a->layer_shell) {
        a->layer_shell = wl_registry_bind(registry, name,
                                          &zwlr_layer_shell_v1_interface,
                                          MIN2(version, 4u));
    }
}

static void wl_registry_global_remove(void *data, struct wl_registry *registry,
                                      uint32_t name) {
    (void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener wl_registry_listener = {
    .global = wl_registry_global,
    .global_remove = wl_registry_global_remove
};

static void wl_output_geometry_cb(void *data, struct wl_output *output,
                                  int32_t x, int32_t y, int32_t pw,
                                  int32_t ph, int32_t subpixel,
                                  const char *make, const char *model,
                                  int32_t transform) {
    (void)data; (void)output; (void)x; (void)y; (void)pw; (void)ph;
    (void)subpixel; (void)make; (void)model; (void)transform;
}

static void wl_output_mode_cb(void *data, struct wl_output *output,
                              uint32_t flags, int32_t width, int32_t height,
                              int32_t refresh) {
    App *a = data;
    (void)refresh;
    if ((flags & WL_OUTPUT_MODE_CURRENT) && width > 0 && height > 0) {
        for (int i = 0; i < a->wl_output_count; i++) {
            if (a->wl_outputs[i] == output) {
                a->wl_output_w[i] = width;
                a->wl_output_h[i] = height;
                break;
            }
        }
    }
}

static void wl_output_done_cb(void *data, struct wl_output *output) {
    (void)data; (void)output;
}

static void wl_output_scale_cb(void *data, struct wl_output *output,
                               int32_t factor) {
    (void)data; (void)output; (void)factor;
}

static void wl_output_name_cb(void *data, struct wl_output *output,
                              const char *name) {
    App *a = data;
    for (int i = 0; i < a->wl_output_count; i++) {
        if (a->wl_outputs[i] == output) {
            snprintf(a->wl_output_names[i], sizeof(a->wl_output_names[i]),
                     "%s", name ? name : "");
            break;
        }
    }
}

static void wl_output_description_cb(void *data, struct wl_output *output,
                                     const char *description) {
    (void)data; (void)output; (void)description;
}

static const struct wl_output_listener wl_output_listener = {
    .geometry = wl_output_geometry_cb,
    .mode = wl_output_mode_cb,
    .done = wl_output_done_cb,
    .scale = wl_output_scale_cb,
    .name = wl_output_name_cb,
    .description = wl_output_description_cb,
};

static const struct wl_keyboard_listener wl_keyboard_listener;

static void wl_seat_capabilities_cb(void *data, struct wl_seat *seat,
                                    uint32_t caps) {
    App *a = data;
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !a->wl_keyboard) {
        a->wl_keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(a->wl_keyboard, &wl_keyboard_listener, a);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && a->wl_keyboard) {
        wl_keyboard_destroy(a->wl_keyboard);
        a->wl_keyboard = NULL;
    }
}

static void wl_seat_name_cb(void *data, struct wl_seat *seat,
                            const char *name) {
    (void)data; (void)seat; (void)name;
}

static const struct wl_seat_listener wl_seat_listener = {
    .capabilities = wl_seat_capabilities_cb,
    .name = wl_seat_name_cb
};

static void wl_keyboard_keymap_cb(void *data, struct wl_keyboard *keyboard,
                                  uint32_t format, int32_t fd, uint32_t size) {
    (void)data; (void)keyboard; (void)format; (void)size;
    if (fd >= 0) close(fd);
}

static void wl_keyboard_enter_cb(void *data, struct wl_keyboard *keyboard,
                                 uint32_t serial, struct wl_surface *surface,
                                 struct wl_array *keys) {
    (void)data; (void)keyboard; (void)serial; (void)surface; (void)keys;
}

static void wl_keyboard_leave_cb(void *data, struct wl_keyboard *keyboard,
                                 uint32_t serial, struct wl_surface *surface) {
    (void)data; (void)keyboard; (void)serial; (void)surface;
}

static void wl_keyboard_key_cb(void *data, struct wl_keyboard *keyboard,
                               uint32_t serial, uint32_t time, uint32_t key,
                               uint32_t state) {
    App *a = data;
    (void)keyboard; (void)serial; (void)time; (void)key;
    if (state == WL_KEYBOARD_KEY_STATE_PRESSED)
        a->running = 0;
}

static void wl_keyboard_modifiers_cb(void *data, struct wl_keyboard *keyboard,
                                     uint32_t serial, uint32_t mods_depressed,
                                     uint32_t mods_latched,
                                     uint32_t mods_locked, uint32_t group) {
    (void)data; (void)keyboard; (void)serial; (void)mods_depressed;
    (void)mods_latched; (void)mods_locked; (void)group;
}

static void wl_keyboard_repeat_info_cb(void *data,
                                       struct wl_keyboard *keyboard,
                                       int32_t rate, int32_t delay) {
    (void)data; (void)keyboard; (void)rate; (void)delay;
}

static const struct wl_keyboard_listener wl_keyboard_listener = {
    .keymap = wl_keyboard_keymap_cb,
    .enter = wl_keyboard_enter_cb,
    .leave = wl_keyboard_leave_cb,
    .key = wl_keyboard_key_cb,
    .modifiers = wl_keyboard_modifiers_cb,
    .repeat_info = wl_keyboard_repeat_info_cb,
};

static void xdg_wm_base_ping_cb(void *data, struct xdg_wm_base *base,
                                uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(base, serial);
}

static const struct xdg_wm_base_listener xdg_wm_base_listener = {
    .ping = xdg_wm_base_ping_cb
};

static void xdg_surface_configure_cb(void *data, struct xdg_surface *surface,
                                     uint32_t serial) {
    App *a = data;
    xdg_surface_ack_configure(surface, serial);
    a->wl_configured = 1;
    if (a->wl_pending_w > 0 && a->wl_pending_h > 0 &&
        (a->wl_pending_w != a->width || a->wl_pending_h != a->height)) {
        a->width = a->wl_pending_w;
        a->height = a->wl_pending_h;
        a->wl_need_resize = 1;
    }
}

static const struct xdg_surface_listener xdg_surface_listener = {
    .configure = xdg_surface_configure_cb
};

static void xdg_toplevel_configure_cb(void *data,
                                      struct xdg_toplevel *toplevel,
                                      int32_t width, int32_t height,
                                      struct wl_array *states) {
    App *a = data;
    (void)toplevel; (void)states;
    if (width > 0) a->wl_pending_w = width;
    if (height > 0) a->wl_pending_h = height;
    if (width <= 0 && a->wl_out_w > 0) a->wl_pending_w = a->wl_out_w;
    if (height <= 0 && a->wl_out_h > 0) a->wl_pending_h = a->wl_out_h;
}

static void xdg_toplevel_close_cb(void *data,
                                  struct xdg_toplevel *toplevel) {
    App *a = data;
    (void)toplevel;
    a->running = 0;
}

static void xdg_toplevel_bounds_cb(void *data,
                                   struct xdg_toplevel *toplevel,
                                   int32_t width, int32_t height) {
    (void)data; (void)toplevel; (void)width; (void)height;
}

static void xdg_toplevel_caps_cb(void *data, struct xdg_toplevel *toplevel,
                                 struct wl_array *caps) {
    (void)data; (void)toplevel; (void)caps;
}

static const struct xdg_toplevel_listener xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure_cb,
    .close = xdg_toplevel_close_cb,
    .configure_bounds = xdg_toplevel_bounds_cb,
    .wm_capabilities = xdg_toplevel_caps_cb,
};

static void layer_surface_configure_cb(void *data,
                                       struct zwlr_layer_surface_v1 *surface,
                                       uint32_t serial, uint32_t width,
                                       uint32_t height) {
    App *a = data;
    zwlr_layer_surface_v1_ack_configure(surface, serial);
    a->wl_configured = 1;
    if (width == 0) width = (uint32_t)a->wl_out_w;
    if (height == 0) height = (uint32_t)a->wl_out_h;
    if (width > 0 && height > 0 &&
        (width != (uint32_t)a->width || height != (uint32_t)a->height)) {
        a->width = (int)width;
        a->height = (int)height;
        a->wl_need_resize = 1;
    }
}

static void layer_surface_closed_cb(void *data,
                                    struct zwlr_layer_surface_v1 *surface) {
    App *a = data;
    (void)surface;
    a->running = 0;
}

static const struct zwlr_layer_surface_v1_listener layer_surface_listener = {
    .configure = layer_surface_configure_cb,
    .closed = layer_surface_closed_cb,
};

static void wayland_buffer_damage(App *a, int i, int x, int y, int w, int h) {
    if (a->wl_bfull[i]) return;
    if (a->wl_bndamage[i] >= (int)(sizeof(a->wl_bdamage[i]) /
                                   sizeof(a->wl_bdamage[i][0]))) {
        a->wl_bfull[i] = 1;
        return;
    }
    int n = a->wl_bndamage[i]++;
    a->wl_bdamage[i][n].x = x;
    a->wl_bdamage[i][n].y = y;
    a->wl_bdamage[i][n].w = w;
    a->wl_bdamage[i][n].h = h;
}

static void wayland_add_damage(App *a, int x, int y, int w, int h) {
    for (int i = 0; i < 2; i++) {
        if (x <= 0 && y <= 0 && w >= a->width && h >= a->height)
            a->wl_bfull[i] = 1;
        else
            wayland_buffer_damage(a, i, x, y, w, h);
    }
    if (a->wl_full_damage) return;
    if (x <= 0 && y <= 0 && w >= a->width && h >= a->height) {
        a->wl_full_damage = 1;
        a->wl_ndamage = 0;
        return;
    }
    if (a->wl_ndamage >= (int)(sizeof(a->wl_damage) / sizeof(a->wl_damage[0]))) {
        a->wl_full_damage = 1;
        a->wl_ndamage = 0;
        return;
    }
    a->wl_damage[a->wl_ndamage].x = x;
    a->wl_damage[a->wl_ndamage].y = y;
    a->wl_damage[a->wl_ndamage].w = w;
    a->wl_damage[a->wl_ndamage].h = h;
    a->wl_ndamage++;
}

static int wayland_free_buffer(App *a) {
    for (int i = 0; i < 2; i++)
        if (a->wl_buffers[i] && !a->wl_busy[i])
            return i;
    return -1;
}

static void wayland_commit(App *a) {
    if (!a->wl_surface) return;
    int idx = wayland_free_buffer(a);
    if (idx < 0) return;   /* the caller will retry after release */

    uint32_t *dst = a->wl_maps[idx];
    int dst_stride = a->wl_stride / 4;

    /* Each transport buffer must hold the complete frame because the
     * compositor may display either one: copy only what changed since
     * this buffer was last filled (its own damage list, which also
     * covers the frames that went to the other buffer meanwhile). */
    if (a->wl_bfull[idx]) {
        for (int y = 0; y < a->height; y++)
            memcpy(dst + (size_t)y * dst_stride,
                   a->pix + (size_t)y * a->pstride,
                   (size_t)a->width * 4);
    } else {
        for (int i = 0; i < a->wl_bndamage[idx]; i++) {
            int rx = a->wl_bdamage[idx][i].x, ry = a->wl_bdamage[idx][i].y;
            int rw = a->wl_bdamage[idx][i].w, rh = a->wl_bdamage[idx][i].h;
            for (int y = ry; y < ry + rh; y++)
                memcpy(dst + (size_t)y * dst_stride + rx,
                       a->pix + (size_t)y * a->pstride + rx,
                       (size_t)rw * 4);
        }
    }
    a->wl_bfull[idx] = 0;
    a->wl_bndamage[idx] = 0;

    if (a->wl_full_damage) {
        wl_surface_damage(a->wl_surface, 0, 0, a->width, a->height);
    } else {
        for (int i = 0; i < a->wl_ndamage; i++) {
            wl_surface_damage(a->wl_surface,
                              a->wl_damage[i].x, a->wl_damage[i].y,
                              a->wl_damage[i].w, a->wl_damage[i].h);
        }
    }

    wl_surface_attach(a->wl_surface, a->wl_buffers[idx], 0, 0);
    wl_surface_commit(a->wl_surface);
    a->wl_busy[idx] = 1;
    a->wl_full_damage = 0;
    a->wl_ndamage = 0;
    wl_display_flush(a->wl_dpy);
}

static int wayland_make_buffer(App *a, int idx) {
    int stride = a->wl_stride;
    size_t size = a->wl_size;
    char name[64];
    snprintf(name, sizeof(name), "/letterglitch-%ld-%d",
             (long)getpid(), idx);

    int fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return 0;
    shm_unlink(name);

    if (ftruncate(fd, (off_t)size) < 0) {
        close(fd);
        return 0;
    }

    void *data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED) {
        close(fd);
        return 0;
    }

    struct wl_shm_pool *pool =
        wl_shm_create_pool(a->wl_shm, fd, (int32_t)size);
    if (!pool) {
        munmap(data, size);
        close(fd);
        return 0;
    }

    a->wl_maps[idx] = data;
    a->wl_buffers[idx] = wl_shm_pool_create_buffer(
        pool, 0, a->width, a->height, stride, WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    close(fd);

    if (!a->wl_buffers[idx]) {
        munmap(data, size);
        a->wl_maps[idx] = NULL;
        return 0;
    }

    a->wl_busy[idx] = 0;
    a->wl_bfull[idx] = 1;
    a->wl_bndamage[idx] = 0;
    wl_buffer_add_listener(a->wl_buffers[idx], &wl_buffer_listener, a);
    return 1;
}

static void wayland_release_buffer(App *a, int wait) {
    if (a->wl_dpy) {
        int guard = 0;
        while (wait && (a->wl_busy[0] || a->wl_busy[1]) &&
               a->wl_dpy && guard++ < 20) {
            struct pollfd pfd;
            pfd.fd = wl_display_get_fd(a->wl_dpy);
            pfd.events = POLLIN;
            pfd.revents = 0;
            if (poll(&pfd, 1, 50) > 0 && (pfd.revents & POLLIN)) {
                if (wl_display_dispatch(a->wl_dpy) < 0) break;
            }
        }
    }
    for (int i = 0; i < 2; i++) {
        if (a->wl_buffers[i]) {
            wl_buffer_destroy(a->wl_buffers[i]);
            a->wl_buffers[i] = NULL;
        }
        if (a->wl_maps[i]) {
            munmap(a->wl_maps[i], a->wl_size);
            a->wl_maps[i] = NULL;
        }
        a->wl_busy[i] = 0;
    }
    a->wl_size = 0;
    if (a->surface) {
        cairo_surface_destroy(a->surface);
        a->surface = NULL;
    }
    a->pix = NULL;
}

static void wayland_setup_buffer(App *a) {
    if (!a->wl_shm || a->width < 1 || a->height < 1) return;

    a->wl_stride = a->width * 4;
    a->wl_size = (size_t)a->wl_stride * (size_t)a->height;

    a->surface = cairo_image_surface_create(
        CAIRO_FORMAT_RGB24, a->width, a->height);
    a->pix = (uint32_t *)cairo_image_surface_get_data(a->surface);
    a->pstride = cairo_image_surface_get_stride(a->surface) / 4;

    if (!a->pix || !wayland_make_buffer(a, 0) || !wayland_make_buffer(a, 1)) {
        fprintf(stderr, "letterglitch: cannot create Wayland buffers\n");
        wayland_release_buffer(a, 1);
        return;
    }

    a->wl_full_damage = 1;
    a->wl_ndamage = 0;
}

static void wayland_cleanup(App *a) {
    wayland_release_buffer(a, 0);

    if (a->wl_keyboard) { wl_keyboard_destroy(a->wl_keyboard); a->wl_keyboard = NULL; }
    if (a->wl_seat) { wl_seat_destroy(a->wl_seat); a->wl_seat = NULL; }
    if (a->layer_surface) {
        zwlr_layer_surface_v1_destroy(a->layer_surface);
        a->layer_surface = NULL;
    }
    if (a->xdg_toplevel) { xdg_toplevel_destroy(a->xdg_toplevel); a->xdg_toplevel = NULL; }
    if (a->xdg_surface) { xdg_surface_destroy(a->xdg_surface); a->xdg_surface = NULL; }
    if (a->wl_surface) { wl_surface_destroy(a->wl_surface); a->wl_surface = NULL; }
    if (a->layer_shell) { zwlr_layer_shell_v1_destroy(a->layer_shell); a->layer_shell = NULL; }
    if (a->xdg_wm_base) { xdg_wm_base_destroy(a->xdg_wm_base); a->xdg_wm_base = NULL; }
    if (a->wl_shm) { wl_shm_destroy(a->wl_shm); a->wl_shm = NULL; }
    if (a->wl_compositor) { wl_compositor_destroy(a->wl_compositor); a->wl_compositor = NULL; }
    for (int i = 0; i < a->wl_output_count; i++) {
        if (a->wl_outputs[i]) {
            wl_output_destroy(a->wl_outputs[i]);
            a->wl_outputs[i] = NULL;
        }
    }
    a->wl_output = NULL;
    a->wl_output_count = 0;
    if (a->wl_registry) { wl_registry_destroy(a->wl_registry); a->wl_registry = NULL; }
    if (a->wl_dpy) {
        wl_display_flush(a->wl_dpy);
        wl_display_disconnect(a->wl_dpy);
        a->wl_dpy = NULL;
    }
}

static int wayland_init(App *a) {
    a->wl_dpy = wl_display_connect(NULL);
    if (!a->wl_dpy) {
        fprintf(stderr, "letterglitch: cannot connect to a Wayland compositor\n");
        return 0;
    }

    a->wl_registry = wl_display_get_registry(a->wl_dpy);
    wl_registry_add_listener(a->wl_registry, &wl_registry_listener, a);
    if (wl_display_roundtrip(a->wl_dpy) < 0) {
        fprintf(stderr, "letterglitch: Wayland registry failed\n");
        return 0;
    }

    if (a->wl_seat_name && !a->wl_seat) {
        a->wl_seat = wl_registry_bind(
            a->wl_registry, a->wl_seat_name,
            &wl_seat_interface, a->wl_seat_ver);
        if (a->wl_seat)
            wl_seat_add_listener(a->wl_seat, &wl_seat_listener, a);
    }
    if (wl_display_roundtrip(a->wl_dpy) < 0) {
        fprintf(stderr, "letterglitch: Wayland seat/output failed\n");
        return 0;
    }

    if (a->wl_output_count == 0) {
        fprintf(stderr, "letterglitch: no Wayland outputs found\n");
        return 0;
    }

    int target = -1;
    if (a->want_output && *a->want_output) {
        for (int i = 0; i < a->wl_output_count; i++) {
            if (!strcmp(a->wl_output_names[i], a->want_output)) {
                target = i;
                break;
            }
        }
        if (target < 0) {
            fprintf(stderr, "letterglitch: output '%s' not found. Available:",
                    a->want_output);
            for (int i = 0; i < a->wl_output_count; i++)
                fprintf(stderr, " %s", a->wl_output_names[i][0]
                        ? a->wl_output_names[i] : "(unnamed)");
            fprintf(stderr, "\n");
            return 0;
        }
    } else if (a->want_output_index >= 0) {
        if (a->want_output_index >= a->wl_output_count) {
            fprintf(stderr, "letterglitch: output index %d out of range "
                            "(%d outputs)\n",
                    a->want_output_index, a->wl_output_count);
            return 0;
        }
        target = a->want_output_index;
    } else {
        target = 0;
    }

    a->wl_output = a->wl_outputs[target];
    a->wl_out_w = a->wl_output_w[target];
    a->wl_out_h = a->wl_output_h[target];

    if (!a->wl_compositor || !a->wl_shm) {
        fprintf(stderr, "letterglitch: missing Wayland compositor/shm\n");
        return 0;
    }

    if (a->backend == BACKEND_WAYLAND_LAYER && !a->layer_shell) {
        if (a->want_wayland == 2) {
            fprintf(stderr, "letterglitch: wlr-layer-shell not available\n");
            return 0;
        }
        fprintf(stderr, "letterglitch: wlr-layer-shell not available; "
                        "using fullscreen Wayland window\n");
        a->backend = BACKEND_WAYLAND_XDG;
    }

    if (a->backend == BACKEND_WAYLAND_XDG && !a->xdg_wm_base) {
        fprintf(stderr, "letterglitch: xdg-shell not available\n");
        return 0;
    }

    a->wl_surface = wl_compositor_create_surface(a->wl_compositor);
    if (!a->wl_surface) {
        fprintf(stderr, "letterglitch: cannot create Wayland surface\n");
        return 0;
    }

    if (a->backend == BACKEND_WAYLAND_LAYER) {
        struct wl_region *region =
            wl_compositor_create_region(a->wl_compositor);
        if (region) {
            wl_surface_set_input_region(a->wl_surface, region);
            wl_region_destroy(region);
        }

        a->layer_surface = zwlr_layer_shell_v1_get_layer_surface(
            a->layer_shell, a->wl_surface, a->wl_output,
            ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "letterglitch");
        if (!a->layer_surface) {
            fprintf(stderr, "letterglitch: cannot create layer surface\n");
            return 0;
        }
        zwlr_layer_surface_v1_add_listener(
            a->layer_surface, &layer_surface_listener, a);
        zwlr_layer_surface_v1_set_anchor(
            a->layer_surface,
            ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
            ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
            ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
            ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
        zwlr_layer_surface_v1_set_exclusive_zone(a->layer_surface, -1);
        zwlr_layer_surface_v1_set_keyboard_interactivity(
            a->layer_surface,
            ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
        zwlr_layer_surface_v1_set_size(a->layer_surface, 0, 0);
    } else {
        xdg_wm_base_add_listener(a->xdg_wm_base, &xdg_wm_base_listener, a);
        a->xdg_surface = xdg_wm_base_get_xdg_surface(
            a->xdg_wm_base, a->wl_surface);
        if (!a->xdg_surface) {
            fprintf(stderr, "letterglitch: cannot create xdg surface\n");
            return 0;
        }
        xdg_surface_add_listener(a->xdg_surface, &xdg_surface_listener, a);
        a->xdg_toplevel = xdg_surface_get_toplevel(a->xdg_surface);
        if (!a->xdg_toplevel) {
            fprintf(stderr, "letterglitch: cannot create xdg toplevel\n");
            return 0;
        }
        xdg_toplevel_add_listener(a->xdg_toplevel, &xdg_toplevel_listener, a);
        xdg_toplevel_set_title(a->xdg_toplevel, "letterglitch");
        xdg_toplevel_set_app_id(a->xdg_toplevel, "letterglitch");
        xdg_toplevel_set_fullscreen(a->xdg_toplevel, NULL);
    }

    wl_surface_commit(a->wl_surface);
    while (!a->wl_configured && !g_quit) {
        if (wl_display_dispatch(a->wl_dpy) < 0) {
            fprintf(stderr, "letterglitch: Wayland configure failed\n");
            return 0;
        }
    }
    if (!a->wl_configured) return 0;

    if (a->wl_need_resize) {
        a->wl_need_resize = 0;
        resize(a, a->width, a->height);
    } else if (!a->pix) {
        resize(a, a->width, a->height);
    }

    if (!a->pix) {
        fprintf(stderr, "letterglitch: cannot allocate Wayland framebuffer\n");
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* Multi-output supervisor                                             */
/* ------------------------------------------------------------------ */

typedef struct {
    struct wl_display *dpy;
    struct wl_registry *registry;
    struct wl_output *outputs[8];
    char names[8][64];
    int count;
} WlOutputList;

static void enum_output_geometry_cb(void *data, struct wl_output *output,
                                    int32_t x, int32_t y, int32_t pw,
                                    int32_t ph, int32_t subpixel,
                                    const char *make, const char *model,
                                    int32_t transform) {
    (void)data; (void)output; (void)x; (void)y; (void)pw; (void)ph;
    (void)subpixel; (void)make; (void)model; (void)transform;
}

static void enum_output_mode_cb(void *data, struct wl_output *output,
                                uint32_t flags, int32_t width, int32_t height,
                                int32_t refresh) {
    (void)data; (void)output; (void)flags; (void)width; (void)height;
    (void)refresh;
}

static void enum_output_done_cb(void *data, struct wl_output *output) {
    (void)data; (void)output;
}

static void enum_output_scale_cb(void *data, struct wl_output *output,
                                 int32_t factor) {
    (void)data; (void)output; (void)factor;
}

static void enum_output_name_cb(void *data, struct wl_output *output,
                                const char *name) {
    WlOutputList *list = data;
    for (int i = 0; i < list->count; i++) {
        if (list->outputs[i] == output) {
            snprintf(list->names[i], sizeof(list->names[i]),
                     "%s", name ? name : "");
            break;
        }
    }
}

static void enum_output_description_cb(void *data, struct wl_output *output,
                                       const char *description) {
    (void)data; (void)output; (void)description;
}

static const struct wl_output_listener enum_output_listener = {
    .geometry = enum_output_geometry_cb,
    .mode = enum_output_mode_cb,
    .done = enum_output_done_cb,
    .scale = enum_output_scale_cb,
    .name = enum_output_name_cb,
    .description = enum_output_description_cb,
};

static void enum_registry_global(void *data, struct wl_registry *registry,
                                 uint32_t name, const char *interface,
                                 uint32_t version) {
    WlOutputList *list = data;
    if (strcmp(interface, wl_output_interface.name)) return;
    if (list->count >= (int)(sizeof(list->outputs) / sizeof(list->outputs[0])))
        return;
    struct wl_output *out = wl_registry_bind(
        registry, name, &wl_output_interface, MIN2(version, 4u));
    if (!out) return;
    int idx = list->count++;
    list->outputs[idx] = out;
    list->names[idx][0] = 0;
    wl_output_add_listener(out, &enum_output_listener, list);
}

static void enum_registry_global_remove(void *data,
                                        struct wl_registry *registry,
                                        uint32_t name) {
    (void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener enum_registry_listener = {
    .global = enum_registry_global,
    .global_remove = enum_registry_global_remove
};

static int wayland_list_outputs(WlOutputList *list) {
    memset(list, 0, sizeof(*list));
    list->dpy = wl_display_connect(NULL);
    if (!list->dpy) {
        fprintf(stderr, "letterglitch: cannot connect to a Wayland compositor\n");
        return 0;
    }
    list->registry = wl_display_get_registry(list->dpy);
    wl_registry_add_listener(list->registry, &enum_registry_listener, list);
    if (wl_display_roundtrip(list->dpy) < 0 ||
        wl_display_roundtrip(list->dpy) < 0) {
        fprintf(stderr, "letterglitch: cannot enumerate Wayland outputs\n");
        return 0;
    }
    return 1;
}

static void wayland_free_outputs(WlOutputList *list) {
    for (int i = 0; i < list->count; i++) {
        if (list->outputs[i]) {
            wl_output_destroy(list->outputs[i]);
            list->outputs[i] = NULL;
        }
    }
    if (list->registry) wl_registry_destroy(list->registry);
    if (list->dpy) wl_display_disconnect(list->dpy);
    list->registry = NULL;
    list->dpy = NULL;
    list->count = 0;
}

static int argv_is_opt(const char *arg, const char *name) {
    if (!strcmp(arg, name)) return 1;
    if (arg[0] == '-' && arg[1] == '-' && !strcmp(arg + 1, name)) return 1;
    return 0;
}

static int run_all_outputs(App *a, int argc, char **argv) {
    WlOutputList list;
    if (!wayland_list_outputs(&list))
        return 1;
    if (list.count == 0) {
        fprintf(stderr, "letterglitch: no Wayland outputs found\n");
        wayland_free_outputs(&list);
        return 1;
    }

    if (a->verbose)
        fprintf(stderr, "letterglitch: starting %d Wayland outputs\n",
                list.count);

    pid_t pids[8];
    int npid = 0;

    for (int i = 0; i < list.count; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            char exe[PATH_MAX];
            ssize_t len = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
            if (len <= 0) _exit(127);
            exe[len] = 0;

            char **av = calloc((size_t)argc + 8, sizeof(*av));
            if (!av) _exit(127);
            int ac = 0;
            av[ac++] = exe;

            for (int j = 1; j < argc; j++) {
                if (argv_is_opt(argv[j], "-all-outputs") ||
                    argv_is_opt(argv[j], "-x11") ||
                    argv_is_opt(argv[j], "-wayland") ||
                    argv_is_opt(argv[j], "-wayland-layer") ||
                    argv_is_opt(argv[j], "-wayland-fullscreen") ||
                    argv_is_opt(argv[j], "-wayland-xdg"))
                    continue;
                if (argv_is_opt(argv[j], "-output") ||
                    argv_is_opt(argv[j], "-output-index")) {
                    j++;
                    continue;
                }
                av[ac++] = argv[j];
            }

            char idx[16];
            snprintf(idx, sizeof(idx), "%d", i);
            av[ac++] = (char *)"-wayland-layer";
            av[ac++] = (char *)"-output-index";
            av[ac++] = idx;
            if (list.names[i][0]) {
                av[ac++] = (char *)"-output";
                av[ac++] = list.names[i];
            }
            av[ac] = NULL;

            execv(exe, av);
            _exit(127);
        } else if (pid > 0) {
            pids[npid++] = pid;
        } else {
            perror("letterglitch: fork");
            for (int j = 0; j < npid; j++) kill(pids[j], SIGTERM);
            wayland_free_outputs(&list);
            return 1;
        }
    }

    wayland_free_outputs(&list);

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);

    while (!g_quit) {
        int status;
        pid_t p = waitpid(-1, &status, 0);
        if (p < 0) {
            if (errno == EINTR) continue;
            break;
        }
        break;   /* one child ended: stop the whole screen */
    }

    for (int i = 0; i < npid; i++)
        kill(pids[i], SIGTERM);
    for (int i = 0; i < npid; i++)
        waitpid(pids[i], NULL, 0);
    return 0;
}

static int run_wayland(App *a) {
    if (!wayland_init(a))
        return 1;

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);

    a->running = 1;
    a->dirty = 1;
    a->start_time = now_sec();
    a->next_glitch = a->start_time + a->speed_ms / 1000.0;

    if (a->verbose) {
        fprintf(stderr,
                "letterglitch: Wayland %dx%d, %dx%d cells (%d x %d), "
                "font %.0fpx, glow %.2f\n",
                a->width, a->height, a->cw, a->ch, a->cols, a->rows,
                a->font_size, a->glow);
    }

    render_full(a);

    double next_frame = now_sec();
    while (a->running && !g_quit) {
        if (wl_display_dispatch_pending(a->wl_dpy) < 0) break;
        wl_display_flush(a->wl_dpy);

        if (a->wl_need_resize) {
            a->wl_need_resize = 0;
            resize(a, a->width, a->height);
            a->dirty = 1;
        }

        double t = now_sec();
        if (a->duration > 0.0 && t - a->start_time >= a->duration)
            break;

        if (wayland_free_buffer(a) >= 0 && t >= next_frame) {
            double interval = a->speed_ms / 1000.0;
            for (int i = 0; i < 8 && t >= a->next_glitch - 0.002; i++) {
                do_glitch(a);
                a->next_glitch += interval;
            }
            if (a->next_glitch < t) a->next_glitch = t + interval;

            int animating = update_colors(a);
            if (animating || a->pending_dirty > 0) a->glow_stale = 1;

            if (a->dirty ||
                (a->glow_buf && ++a->glow_age >= GLOW_EVERY && a->glow_stale)) {
                render_full(a);
                a->frames++;
            } else if (a->pending_dirty > 0) {
                if (draw_dirty_cells(a) > 0) {
                    present_dirty(a);
                    a->frames++;
                }
            }

            next_frame += 1.0 / a->fps;
            if (next_frame < t) next_frame = t + 1.0 / a->fps;

            if (a->verbose) {
                double lnow = now_sec();
                if (lnow - a->last_log >= 1.0) {
                    fprintf(stderr, "letterglitch: %.1f fps (wayland)\n",
                            (double)a->frames / (lnow - a->last_log));
                    a->frames = 0;
                    a->last_log = lnow;
                }
            }
        }

        double dt = next_frame - now_sec();
        int timeout;
        if (wayland_free_buffer(a) < 0) {
            timeout = 50; /* wait for buffer release */
        } else if (dt <= 0.0) {
            timeout = 0;
        } else {
            timeout = (int)(dt * 1000.0);
            if (timeout > 250) timeout = 250;
        }

        struct pollfd pfd;
        pfd.fd = wl_display_get_fd(a->wl_dpy);
        pfd.events = POLLIN;
        pfd.revents = 0;
        int pr = poll(&pfd, 1, timeout);
        if (pr < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (pfd.revents & POLLIN) {
            if (wl_display_dispatch(a->wl_dpy) < 0) break;
        }
        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
    }

    return 0;
}
#else
static void wayland_add_damage(App *a, int x, int y, int w, int h) {
    (void)a; (void)x; (void)y; (void)w; (void)h;
}
static void wayland_commit(App *a) { (void)a; }
static void wayland_setup_buffer(App *a) { (void)a; }
static void wayland_release_buffer(App *a, int wait) { (void)a; (void)wait; }
static void wayland_cleanup(App *a) { (void)a; }
static int run_wayland(App *a) {
    (void)a;
    fprintf(stderr, "letterglitch: Wayland support not compiled in\n");
    return 1;
}
static int run_all_outputs(App *a, int argc, char **argv) {
    (void)a; (void)argc; (void)argv;
    fprintf(stderr, "letterglitch: Wayland support not compiled in\n");
    return 1;
}
#endif

int main(int argc, char **argv) {
    App a;
    memset(&a, 0, sizeof(a));

    a.want_output_index = -1;
    snprintf(a.font, sizeof(a.font), "%s", "monospace");
    a.font_size = 32.0;
    a.speed_ms = 33.0;
    a.fade_ms = 300.0;
    a.density = 0.05;
    a.fps = 30.0;
    a.glow = 0.0;
    a.vignette = 1;
    a.brightness = 1.0;
    a.smooth = 1;
    a.charset = DEFAULT_CHARS;
    a.bg.r = 0x10 / 255.0f;
    a.bg.g = 0x10 / 255.0f;
    a.bg.b = 0x10 / 255.0f;
    a.seed = (unsigned)(time(NULL) ^ (long)getpid() * 2654435761u);
    a.blank_cursor = None;
    a.width = 960;
    a.height = 540;

    if (!parse_palette(&a, DEFAULT_COLORS)) return 1;

    int size_w = 0, size_h = 0;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        /* xscreensaver usa le opzioni con due trattini: normalizziamole. */
        if (arg[0] == '-' && arg[1] == '-' && arg[2] != '\0') arg++;
        const char *val = (i + 1 < argc) ? argv[i + 1] : NULL;

#define NEEDVAL()                                                          \
        do {                                                               \
            if (!val) {                                                    \
                fprintf(stderr, "letterglitch: %s requires a value\n",   \
                        arg);                                              \
                return 1;                                                  \
            }                                                              \
        } while (0)

        if (!strcmp(arg, "-help") || !strcmp(arg, "--help") ||
            !strcmp(arg, "-h")) {
            usage(argv[0], stdout);
            return 0;
        } else if (!strcmp(arg, "-version")) {
            printf("letterglitch %s\n", VERSION);
            return 0;
        } else if (!strcmp(arg, "-colors")) {
            NEEDVAL();
            if (!parse_palette(&a, val)) return 1;
            i++;
        } else if (!strcmp(arg, "-bg")) {
            NEEDVAL();
            if (!parse_hex_color(val, &a.bg)) {
                fprintf(stderr, "letterglitch: invalid color: %s\n", val);
                return 1;
            }
            i++;
        } else if (!strcmp(arg, "-chars")) {
            NEEDVAL();
            a.charset = val;
            if (!*val) {
                fprintf(stderr, "letterglitch: empty charset\n");
                return 1;
            }
            i++;
        } else if (!strcmp(arg, "-font")) {
            NEEDVAL();
            snprintf(a.font, sizeof(a.font), "%s", val);
            i++;
        } else if (!strcmp(arg, "-fontsize")) {
            NEEDVAL();
            if (!parse_double(val, &a.font_size) || a.font_size < 1) {
                fprintf(stderr, "letterglitch: invalid font size\n");
                return 1;
            }
            i++;
        } else if (!strcmp(arg, "-cellw")) {
            NEEDVAL();
            a.cell_w = atoi(val);
            i++;
        } else if (!strcmp(arg, "-cellh")) {
            NEEDVAL();
            a.cell_h = atoi(val);
            i++;
        } else if (!strcmp(arg, "-brightness")) {
            NEEDVAL();
            if (!parse_double(val, &a.brightness)) return 1;
            i++;
        } else if (!strcmp(arg, "-glow")) {
            NEEDVAL();
            if (!parse_double(val, &a.glow)) return 1;
            if (a.glow < 0) a.glow = 0;
            if (a.glow > 1) a.glow = 1;
            i++;
        } else if (!strcmp(arg, "-no-glow")) {
            a.glow = 0;
        } else if (!strcmp(arg, "-vignette")) {
            a.vignette = 1;
        } else if (!strcmp(arg, "-no-vignette")) {
            a.vignette = 0;
        } else if (!strcmp(arg, "-smooth")) {
            a.smooth = 1;
        } else if (!strcmp(arg, "-no-smooth")) {
            a.smooth = 0;
        } else if (!strcmp(arg, "-speed")) {
            NEEDVAL();
            if (!parse_double(val, &a.speed_ms) || a.speed_ms < 1) return 1;
            i++;
        } else if (!strcmp(arg, "-density")) {
            NEEDVAL();
            if (!parse_double(val, &a.density)) return 1;
            if (a.density < 0) a.density = 0;
            if (a.density > 1) a.density = 1;
            i++;
        } else if (!strcmp(arg, "-fade")) {
            NEEDVAL();
            if (!parse_double(val, &a.fade_ms) || a.fade_ms < 0) return 1;
            i++;
        } else if (!strcmp(arg, "-fps")) {
            NEEDVAL();
            if (!parse_double(val, &a.fps) || a.fps < 1) return 1;
            if (a.fps > 240) a.fps = 240;
            i++;
        } else if (!strcmp(arg, "-seed")) {
            NEEDVAL();
            a.seed = (unsigned)strtoul(val, NULL, 0);
            i++;
        } else if (!strcmp(arg, "-duration")) {
            NEEDVAL();
            if (!parse_double(val, &a.duration) || a.duration < 0) return 1;
            i++;
        } else if (!strcmp(arg, "-preview")) {
            a.preview = 1;
            /* optional size argument, e.g. "-preview 960x540" */
            if (val && strchr(val, 'x') && parse_size(val, &size_w, &size_h))
                i++;
        } else if (!strcmp(arg, "-wayland")) {
            a.want_wayland = 1;
            a.backend = BACKEND_WAYLAND_LAYER;
        } else if (!strcmp(arg, "-wayland-layer")) {
            a.want_wayland = 2;
            a.backend = BACKEND_WAYLAND_LAYER;
        } else if (!strcmp(arg, "-wayland-fullscreen") ||
                   !strcmp(arg, "-wayland-xdg")) {
            a.want_wayland = 3;
            a.backend = BACKEND_WAYLAND_XDG;
        } else if (!strcmp(arg, "-output")) {
            NEEDVAL();
            a.want_output = val;
            i++;
        } else if (!strcmp(arg, "-output-index")) {
            NEEDVAL();
            a.want_output_index = atoi(val);
            i++;
        } else if (!strcmp(arg, "-all-outputs")) {
            a.all_outputs = 1;
            if (a.backend == BACKEND_X11) {
                a.backend = BACKEND_WAYLAND_LAYER;
                a.want_wayland = 2;
            }
        } else if (!strcmp(arg, "-x11")) {
            a.want_wayland = 0;
            a.backend = BACKEND_X11;
        } else if (!strcmp(arg, "-root")) {
            a.root_mode = 1;
        } else if (!strcmp(arg, "-window") || !strcmp(arg, "-window-id")) {
            NEEDVAL();
            a.window_id = (Window)strtoul(val, NULL, 0);
            if (!a.window_id) {
                fprintf(stderr, "letterglitch: invalid window\n");
                return 1;
            }
            i++;
        } else if (!strcmp(arg, "-display")) {
            NEEDVAL();
            a.display_name = val;
            i++;
        } else if (!strcmp(arg, "-size")) {
            NEEDVAL();
            if (!parse_size(val, &size_w, &size_h)) {
                fprintf(stderr, "letterglitch: invalid size: %s\n", val);
                return 1;
            }
            i++;
        } else if (!strcmp(arg, "-snapshot")) {
            NEEDVAL();
            a.snapshot = val;
            i++;
        } else if (!strcmp(arg, "-verbose")) {
            a.verbose = 1;
        } else if (!strcmp(arg, "-no-shm")) {
            a.no_shm = 1;
        } else if (!strcmp(arg, "-silent")) {
            /* xscreensaver compatibility, ignored */
        } else if (!strcmp(arg, "-noinstall") || !strcmp(arg, "-install") ||
                   !strcmp(arg, "-noreset") || !strcmp(arg, "-reset")) {
            /* xscreensaver compatibility, ignored */
        } else if (!strcmp(arg, "-pair")) {
            /* xscreensaver compatibility, ignored */
        } else {
            fprintf(stderr, "letterglitch: unknown option '%s' "
                            "(use -help)\n", arg);
        }
#undef NEEDVAL
    }

    if (a.backend != BACKEND_X11 &&
        (a.preview || a.root_mode || a.window_id != None)) {
        fprintf(stderr, "letterglitch: -preview, -root and -window are X11-only\n");
        return 1;
    }
    if (a.backend != BACKEND_X11 && a.backend != BACKEND_WAYLAND_LAYER &&
        (a.want_output || a.want_output_index >= 0 || a.all_outputs)) {
        fprintf(stderr, "letterglitch: output selection requires -wayland-layer\n");
        return 1;
    }

    if (a.all_outputs) {
        if (a.snapshot) {
            fprintf(stderr, "letterglitch: -all-outputs cannot be used with -snapshot\n");
            return 1;
        }
        int rc = run_all_outputs(&a, argc, argv);
        free(a.palette);
        return rc;
    }

    (void)size_w;
    (void)size_h;

    a.prng = a.seed ? a.seed : 1u;
    if (a.prng == 0) a.prng = 1;

    if (!decode_charset(&a)) {
        fprintf(stderr, "letterglitch: empty charset\n");
        return 1;
    }

    measure_font(&a);
    setup_fonts(&a);

    /* ---------------- snapshot: no X server needed ---------------- */
    if (a.snapshot) {
        int w = size_w > 0 ? size_w : 1920;
        int h = size_h > 0 ? size_h : 1080;
        a.width = w;
        a.height = h;
        alloc_glow(&a);
        build_grid(&a);

        cairo_surface_t *img =
            cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
        cairo_surface_flush(img);
        a.pix = (uint32_t *)cairo_image_surface_get_data(img);
        if (!a.pix) {
            fprintf(stderr, "letterglitch: invalid image size\n");
            return 1;
        }
        a.pstride = cairo_image_surface_get_stride(img) / 4;
        paint_all(&a);
        cairo_surface_mark_dirty(img);
        a.pix = NULL;

        cairo_status_t st = cairo_surface_write_to_png(img, a.snapshot);
        cairo_surface_destroy(img);

        cleanup(&a);

        if (st != CAIRO_STATUS_SUCCESS) {
            fprintf(stderr, "letterglitch: cannot write %s: %s\n",
                    a.snapshot, cairo_status_to_string(st));
            return 1;
        }
        return 0;
    }

    /* ---------------- Wayland mode ---------------- */
    if (a.backend != BACKEND_X11) {
        int rc = run_wayland(&a);
        cleanup(&a);
        return rc;
    }

    /* ---------------- X11 mode ---------------- */
    if (!open_display(&a)) {
        free(a.palette);
        return 1;
    }

    const char *env_win = getenv("XSCREENSAVER_WINDOW");
    Window explicit_win = a.window_id;

    if (explicit_win != None) {
        if (!use_existing_window(&a, explicit_win, 1)) return 1;
    } else if (env_win && *env_win) {
        Window w = (Window)strtoul(env_win, NULL, 0);
        if (!w || !use_existing_window(&a, w, 1)) return 1;
    } else if (a.root_mode) {
        if (!use_root_window(&a)) return 1;
    } else {
        if (a.preview) {
            if (size_w > 0 && size_h > 0) {
                a.width = size_w;
                a.height = size_h;
            }
        } else {
            a.width = DisplayWidth(a.dpy, a.screen);
            a.height = DisplayHeight(a.dpy, a.screen);
        }
        if (!create_own_window(&a)) return 1;
        /* let the server settle the map */
        XSync(a.dpy, False);
    }

    if (!a.embedded) {
        /* the generated ConfigureNotify may already have resized us */
        if (a.width < 1 || a.height < 1) {
            a.width = DisplayWidth(a.dpy, a.screen);
            a.height = DisplayHeight(a.dpy, a.screen);
        }
    }

    a.width = a.width > 0 ? a.width : 640;
    a.height = a.height > 0 ? a.height : 480;

    setup_buffer(&a);
    alloc_glow(&a);
    build_grid(&a);

    XGCValues gcv;
    memset(&gcv, 0, sizeof(gcv));
    gcv.graphics_exposures = False;
    a.gc = XCreateGC(a.dpy, a.win, GCGraphicsExposures, &gcv);

    if (a.verbose) {
        fprintf(stderr,
                "letterglitch: %dx%d, %dx%d cells (%d x %d), font %.0fpx, "
                "glow %.2f\n",
                a.width, a.height, a.cw, a.ch, a.cols, a.rows,
                a.font_size, a.glow);
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);

    a.running = 1;
    a.dirty = 1;
    a.start_time = now_sec();
    a.next_glitch = a.start_time + a.speed_ms / 1000.0;

    render_full(&a);

    double next_frame = a.start_time;

    while (a.running && !g_quit) {
        while (XPending(a.dpy)) {
            XEvent e;
            XNextEvent(a.dpy, &e);
            handle_event(&a, &e);
        }
        if (!a.running || g_quit) break;

        double t = now_sec();
        if (a.duration > 0.0 && t - a.start_time >= a.duration)
            break;

        if (t >= next_frame) {
            /* i glitch seguono il loro ritmo ma si applicano ai frame */
            double interval = a.speed_ms / 1000.0;
            for (int i = 0; i < 8 && t >= a.next_glitch - 0.002; i++) {
                do_glitch(&a);
                a.next_glitch += interval;
            }
            if (a.next_glitch < t) a.next_glitch = t + interval;

            int animating = update_colors(&a);
            if (animating || a.pending_dirty > 0) a.glow_stale = 1;

            if (a.dirty ||
                (a.glow_buf && ++a.glow_age >= GLOW_EVERY && a.glow_stale)) {
                render_full(&a);
                a.frames++;
            } else if (a.pending_dirty > 0) {
                if (draw_dirty_cells(&a) > 0) {
                    present_dirty(&a);
                    a.frames++;
                }
            }

            next_frame += 1.0 / a.fps;
            if (next_frame < t) next_frame = t + 1.0 / a.fps;

            if (a.verbose) {
                double lnow = now_sec();
                if (lnow - a.last_log >= 1.0) {
                    fprintf(stderr, "letterglitch: %.1f fps (%s)\n",
                            (double)a.frames / (lnow - a.last_log),
                            a.use_shm ? "shm" : "putimage");
                    a.frames = 0;
                    a.last_log = lnow;
                }
            }
        }

        double dt = next_frame - now_sec();
        if (dt < 0.0) dt = 0.0;
        if (dt > 0.25) dt = 0.25;

        fd_set fds;
        FD_ZERO(&fds);
        int fd = ConnectionNumber(a.dpy);
        FD_SET(fd, &fds);

        struct timeval tv;
        tv.tv_sec = (time_t)dt;
        tv.tv_usec = (suseconds_t)((dt - (double)tv.tv_sec) * 1e6);

        select(fd + 1, &fds, NULL, NULL, &tv);
    }

    /* cleanup */
    cleanup(&a);
    return 0;
}
