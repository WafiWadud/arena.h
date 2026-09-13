/*
 * arena.h - Single-header arena allocator
 *
 * USAGE
 *   Define ARENA_IMPLEMENTATION in exactly one .c/.cpp file before including:
 *
 *     #define ARENA_IMPLEMENTATION
 *     #include "arena.h"
 *
 *   All other translation units just #include "arena.h" normally.
 *
 * QUICK START
 *   Arena a = arena_create(1024 * 1024); // 1 MB
 *   void *p = arena_alloc(&a, 64);
 *   void *q = arena_alloc_aligned(&a, 128, 16);
 *
 *   size_t mark = arena_mark(&a);
 *   // ... temporary allocations ...
 *   arena_release(&a, mark);   // roll back to mark
 *
 *   arena_reset(&a);           // wipe everything (keep backing buffer)
 *   arena_resize(&a, 2 * 1024 * 1024); // grow the backing buffer
 *   arena_destroy(&a);         // free backing buffer
 *
 * License:
 *   See end of file for license information.
 */

#include <stddef.h>
#include <stdlib.h>

/* Arena - Linear allocator with save/restore capability
 *
 * An arena allocator is a simple, efficient memory manager that allocates
 * from a contiguous buffer. It supports mark/release to roll back to a
 * previous state, making it ideal for temporary allocations.
 *
 * Fields:
 *   data      - Pointer to the backing buffer
 *   capacity  - Total size of the backing buffer in bytes
 *   offset    - Current allocation position (0 = empty)
 */
typedef struct {
  unsigned char *data;
  size_t capacity;
  size_t offset;
} Arena;

/* Lifecycle */

/* arena_create - Initialize a new arena with the specified capacity
 *
 * Args:
 *   size - Size of the backing buffer in bytes
 *
 * Returns:
 *   A new Arena struct with allocated memory. Check arena.data != NULL
 *   to verify allocation succeeded.
 */
static Arena arena_create(size_t size);

/* arena_destroy - Free the arena's backing buffer
 *
 * Args:
 *   arena - Pointer to the arena to destroy
 *
 * Note: After calling, arena->data is NULL and arena is unusable
 *       until arena_create is called again.
 */
static void arena_destroy(Arena *arena);

/* arena_reset - Clear all allocations without freeing the backing buffer
 *
 * Args:
 *   arena - Pointer to the arena to reset
 *
 * Note: This does not zero the memory, just resets the offset to 0.
 *       Existing pointers remain valid but data is considered invalid.
 */
static inline void arena_reset(Arena *arena);

/* arena_resize - Grow or shrink the backing buffer
 *
 * Args:
 *   arena    - Pointer to the arena to resize
 *   new_size - New capacity in bytes
 *
 * Note: Reallocates the backing buffer. Existing pointers may become
 *       invalid after this call. The offset is preserved if new_size
 *       is larger; behavior is undefined if new_size < current offset.
 */
static inline void arena_resize(Arena *arena, size_t new_size);

/* Allocation */

/* arena_alloc - Allocate unaligned memory from the arena
 *
 * Args:
 *   arena - Pointer to the arena
 *   size  - Number of bytes to allocate
 *
 * Returns:
 *   Pointer to allocated memory, or NULL if insufficient space.
 *
 * Note: The pointer is valid until arena_reset, arena_release, or
 *       arena_destroy is called.
 */
static void *arena_alloc(Arena *arena, size_t size);

/* arena_alloc_aligned - Allocate aligned memory from the arena
 *
 * Args:
 *   arena - Pointer to the arena
 *   size  - Number of bytes to allocate
 *   align - Alignment requirement in bytes (must be power of 2)
 *
 * Returns:
 *   Pointer to aligned memory, or NULL if insufficient space.
 *
 * Note: The pointer is valid until arena_reset, arena_release, or
 *       arena_destroy is called.
 */
static void *arena_alloc_aligned(Arena *arena, size_t size, size_t align);

/* Save / restore */

/* arena_mark - Save the current allocation position
 *
 * Args:
 *   arena - Pointer to the arena
 *
 * Returns:
 *   A mark value representing the current offset. Use with arena_release
 *   to restore the arena to this state.
 */
static inline size_t arena_mark(const Arena *arena);

/* arena_release - Restore the arena to a previously marked position
 *
 * Args:
 *   arena - Pointer to the arena
 *   mark  - A value returned by a previous arena_mark call
 *
 * Note: All allocations made after the mark are discarded, but the
 *       backing buffer is not freed. Pointers to discarded memory
 *       become invalid.
 */
static inline void arena_release(Arena *arena, size_t mark);

#ifdef ARENA_IMPLEMENTATION

/* arena__align_forward - Internal helper to align a pointer forward
 *
 * Args:
 *   ptr   - The current pointer value (as size_t)
 *   align - The alignment requirement (must be power of 2)
 *
 * Returns:
 *   The smallest value >= ptr that is aligned to 'align' bytes
 */
static size_t arena__align_forward(size_t ptr, size_t align) {
  size_t mod = ptr % align;
  if (mod != 0)
    ptr += align - mod;
  return ptr;
}

static Arena arena_create(size_t size) {
  Arena a;
  a.data = (unsigned char *)malloc(size);
  a.capacity = size;
  a.offset = 0;
  return a;
}

static void arena_destroy(Arena *arena) {
  free(arena->data);
  arena->data = NULL;
  arena->capacity = 0;
  arena->offset = 0;
}

static inline void arena_reset(Arena *arena) { arena->offset = 0; }

static inline void arena_resize(Arena *arena, size_t new_size) {
  arena->data = (unsigned char *)realloc(arena->data, new_size);
  arena->capacity = new_size;
}

static void *arena_alloc(Arena *arena, size_t size) {
  if (arena->offset + size > arena->capacity)
    return NULL;

  void *ptr = arena->data + arena->offset;
  arena->offset += size;
  return ptr;
}

static void *arena_alloc_aligned(Arena *arena, size_t size, size_t align) {
  size_t current = (size_t)(arena->data + arena->offset);
  size_t aligned = arena__align_forward(current, align);
  size_t new_offset = aligned - (size_t)arena->data + size;

  if (new_offset > arena->capacity)
    return NULL;

  arena->offset = new_offset;
  return (void *)aligned;
}

static inline size_t arena_mark(const Arena *arena) { return arena->offset; }

static inline void arena_release(Arena *arena, size_t mark) {
  arena->offset = mark;
}

#endif /* ARENA_IMPLEMENTATION */

/*
 * MIT License
 *
 * Copyright (c) 2026 Wafi Nashwan Wadud
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
