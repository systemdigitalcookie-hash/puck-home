// PSRAM allocators for LVGL widgets and mbedTLS. Arduino ESP32 3.x is built with
// CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC, so TLS handshakes take 2 x 16 KB from
// internal RAM and fail when the largest free block is ~30 KB (MBEDTLS_ERR_SSL_ALLOC_FAILED).
// CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC is off in the prebuilt core; MBEDTLS_PLATFORM_MEMORY
// is on, so mbedtls_platform_set_calloc_free can move those buffers to PSRAM at runtime.
#pragma once
#include <stddef.h>
#include <stdlib.h>
#include <esp_heap_caps.h>
#include "mbedtls/platform.h"

static void *mem_ps_malloc(size_t s) {
  if (!s) s = 1;
  void *p = heap_caps_malloc(s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_malloc(s, MALLOC_CAP_8BIT);
  return p;
}
static void mem_ps_free(void *p) { if (p) heap_caps_free(p); }
static void *mem_ps_realloc(void *p, size_t s) {
  if (!p) return mem_ps_malloc(s);
  if (!s) { mem_ps_free(p); return NULL; }
  void *n = heap_caps_realloc(p, s, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!n) n = heap_caps_realloc(p, s, MALLOC_CAP_8BIT);
  return n;
}
static void *mem_ps_calloc(size_t n, size_t sz) {
  if (n && sz > (SIZE_MAX / n)) return NULL;
  size_t bytes = n * sz;
  if (!bytes) bytes = 1;
  void *p = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_calloc(1, bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return p;
}

// LVGL lv_conf.h names
#define lv_ps_malloc  mem_ps_malloc
#define lv_ps_free    mem_ps_free
#define lv_ps_realloc mem_ps_realloc

static void mem_ps_init_tls(void) {
  static int hooked = 0;
  if (hooked) return;
  mbedtls_platform_set_calloc_free(mem_ps_calloc, mem_ps_free);
  hooked = 1;
}
