/* OpenDIADS-RTE -- the D35 observability ring.
 *
 * Shape, per D35: one ring, one writer. The scan-loop side owns a fixed-size array of
 * fixed-size records, a wrap index, and a write count. No locks, no atomics (C89), no heap
 * on the RT path. Every record's first field is a monotonically increasing sequence number;
 * the reader takes a snapshot into its own buffer and discards any record whose sequence
 * shows a discontinuity (the LTTng tear-discard rule).
 *
 * The ring is deliberately NOT a field of `odi_vm_ctx`: D38 freezes that layout, and a
 * diagnostic buffer is host-side data (L5 `opendiads-diag`), not VM state. The scheduler
 * takes a pointer to a ring and writes to it; a run without observability passes NULL.
 *
 * No file-scope mutable state (T-2): the ring is caller-provided storage.
 */
#include <stddef.h>

#include "opendiads_ring.h"

void odi_ring_init(odi_ring *ring, odi_ring_record *storage, odi_u32 capacity)
{
    odi_u32 i;

    if (ring == NULL || storage == NULL) {
        return;
    }
    ring->records = storage;
    ring->capacity = capacity;
    ring->head = 0;
    ring->written = 0;
    ring->dropped = 0;
    for (i = 0; i < capacity; i++) {
        storage[i].seq = 0;
        storage[i].kind = 0;
        storage[i].a = 0;
        storage[i].b = 0;
    }
}

/* The write side: O(1), never blocks, never allocates. A full ring overwrites the oldest
 * record and counts the loss -- dropping is the RT-safe choice (a blocking writer would put
 * a reader's pace on the scan loop). */
void odi_ring_write(odi_ring *ring, odi_u8 kind, odi_u32 a, odi_u32 b)
{
    odi_ring_record *r;

    if (ring == NULL || ring->records == NULL || ring->capacity == 0) {
        return;
    }
    if (ring->written >= ring->capacity) {
        ring->dropped++;
    }
    r = &ring->records[ring->head];
    /* Sequence is assigned before the payload fields so a reader that samples mid-write
     * sees a NEW sequence with a stale body, which the discard rule catches. */
    r->seq = ring->written + 1;
    r->kind = kind;
    r->a = a;
    r->b = b;

    ring->head++;
    if (ring->head >= ring->capacity) {
        ring->head = 0;
    }
    ring->written++;
}

odi_u32 odi_ring_snapshot(const odi_ring *ring, odi_ring_record *out, odi_u32 max)
{
    odi_u32 n;
    odi_u32 start;
    odi_u32 i;
    odi_u32 kept;
    odi_u32 prev;

    if (ring == NULL || ring->records == NULL || out == NULL || max == 0) {
        return 0;
    }

    /* Newest-first order is not used here: the caller wants chronological records, so the
     * snapshot starts at the oldest surviving slot. */
    n = ring->written < ring->capacity ? ring->written : ring->capacity;
    start = ring->written < ring->capacity ? 0 : ring->head;

    kept = 0;
    prev = 0;
    for (i = 0; i < n && kept < max; i++) {
        const odi_ring_record *src;
        src = &ring->records[(start + i) % ring->capacity];
        /* Tear discard: sequences must be strictly increasing. A zero (slot never written)
         * or a non-increasing value means the slot was recycled under us. */
        if (src->seq == 0 || (prev != 0 && src->seq <= prev)) {
            continue;
        }
        out[kept] = *src;
        prev = src->seq;
        kept++;
    }
    return kept;
}

odi_u32 odi_ring_written(const odi_ring *ring)
{
    return ring == NULL ? 0 : ring->written;
}

odi_u32 odi_ring_dropped(const odi_ring *ring)
{
    return ring == NULL ? 0 : ring->dropped;
}