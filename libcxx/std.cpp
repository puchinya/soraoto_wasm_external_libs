#include "std.h"

// Blocks have sizes of powers of two. A free one waits in the list of its size.
extern "C" {
extern unsigned char __heap_base;
struct block { size_t kind; block *next; };
static block *waiting[32];
static size_t top;
void *malloc(size_t n) {
  size_t kind = 5;
  while (kind < 31 && (size_t(1) << kind) < n + 16) kind++;
  if ((size_t(1) << kind) < n + 16 || n + 16 < n) return nullptr;
  if (block *b = waiting[kind]) { waiting[kind] = b->next; return reinterpret_cast<char *>(b) + 16; }
  if (!top) top = (reinterpret_cast<size_t>(&__heap_base) + 15) & ~size_t(15);
  size_t end = top + (size_t(1) << kind), have = __builtin_wasm_memory_size(0) << 16;
  if (end < top || (end > have && __builtin_wasm_memory_grow(0, (end - have + 65535) >> 16) == size_t(-1))) return nullptr;
  block *b = reinterpret_cast<block *>(top);
  top = end; b->kind = kind;
  return reinterpret_cast<char *>(b) + 16;
}
void free(void *p) { if (p) { block *b = reinterpret_cast<block *>(static_cast<char *>(p) - 16); b->next = waiting[b->kind]; waiting[b->kind] = b; } }
// The compiler makes an instruction of these three.
void *memcpy(void *to, const void *from, size_t n) { return __builtin_memcpy(to, from, n); }
void *memmove(void *to, const void *from, size_t n) { return __builtin_memmove(to, from, n); }
void *memset(void *to, int c, size_t n) { return __builtin_memset(to, c, n); }
}
/** Without memory the module stops, and its page gets an error. */
void *operator new(size_t n) { void *p = malloc(n); if (!p) __builtin_trap(); return p; }
void operator delete(void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }
