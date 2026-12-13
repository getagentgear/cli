#ifndef AGENTGEAR_BANNER_H
#define AGENTGEAR_BANNER_H

#include <stddef.h>
#include <stdint.h>

#define AGX_HOLD_LIMIT 4096u
#define AGX_HOLD_TIMEOUT_MS 200u
#define AGX_ARM_WINDOW_MS 4000u

typedef enum {
    AGX_EV_OUTPUT,
    AGX_EV_REMOVED,
    AGX_EV_DISARMED
} agx_event_kind;

typedef void (*agx_event_fn)(void *ctx, agx_event_kind kind, const uint8_t *data, size_t len);

typedef enum {
    AGX_WATCH_ARMED,
    AGX_WATCH_TIMED_OUT,
    AGX_WATCH_REMOVED
} agx_watch_state;

typedef struct {
    agx_event_fn emit;
    void *ctx;

    agx_watch_state watch;
    uint64_t armed_at_ms;
    uint64_t last_held_ms;

    uint8_t held[AGX_HOLD_LIMIT + 1];
    size_t held_len;
    int holding;

    int line_no;
    int scan;
    size_t start_index;
    int start_digits;
    size_t line_begin;
    size_t recognised_end;
    uint8_t text[256];
    size_t text_len;
    int text_overflow;
} agx_filter;

void agx_filter_init(agx_filter *f, agx_event_fn emit, void *ctx, uint64_t now_ms);

void agx_filter_feed(agx_filter *f, const uint8_t *data, size_t len, uint64_t now_ms);

void agx_filter_keystroke(agx_filter *f, uint64_t now_ms);

void agx_filter_resize(agx_filter *f, uint64_t now_ms);

void agx_filter_tick(agx_filter *f, uint64_t now_ms);

int agx_filter_wait_ms(const agx_filter *f, uint64_t now_ms);

void agx_filter_finish(agx_filter *f, uint64_t now_ms);

#endif
