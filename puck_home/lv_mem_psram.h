// LVGL malloc/free/realloc from PSRAM (internal fallback). Used by lv_conf.h.
#pragma once
#include <stddef.h>
#include <esp_heap_caps.h>

static inline void *lv_ps_malloc(size_t s) {
  if (!s) s = 1;
  void *p = heap_caps_malloc(s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_malloc(s, MALLOC_CAP_8BIT);
  return p;
}
static inline void lv_ps_free(void *p) { if (p) heap_caps_free(p); }
static inline void *lv_ps_realloc(void *p, size_t s) {
  if (!p) return lv_ps_malloc(s);
  if (!s) { lv_ps_free(p); return NULL; }
  void *n = heap_caps_realloc(p, s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!n) n = heap_caps_realloc(p, s, MALLOC_CAP_8BIT);
  return n;
}
