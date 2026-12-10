/* OpenDIADS-RTE -- the D35 observability ring (internal header).
 *
 * NOT part of the public ABI: `opendiads_bc.h` stays the one include header a consumer
 * needs (D38). This file is the umbrellas' internal sibling: it declares the diagnostic
 * ring the scheduler writes into and the L5 diag crate reads from. source-layout.md §3
 * sanctions internal convenience headers; the public face is unchanged.
 *
 * The ring is caller-provided storage: the host allocates `odi_ring_record[capacity]` and
 * passes it to `odi_ring_init`. No heap on the RT path, no file-scope mutable state (T-2).
 */
#ifndef OPENDIADS_RING_H
#define OPENDIADS_RING_H

#include "opendiads_bc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Record kinds the core writes. A v1 core emits pass-begin/pass-end and faults; the enum is
 * append-only so a host reader can ignore kinds it does not know. */
#define ODI_RING_PASS_BEGIN 0x01
#define ODI_RING_PASS_END   0x02
#define ODI_RING_FAULT      0x03

/* One fixed-size record. `seq` is first by D35 so a mid-write sample is detectable. */
typedef struct odi_ring_record {
    odi_u32 seq;    /* monotonically increasing from 1; 0 means the slot is unwritten */
    odi_u8  kind;   /* ODI_RING_* */
    odi_u8  pad0;
    odi_u16 pad1;
    /* Payloads, per kind:
     *   PASS_BEGIN: a = pass index, b = pc at entry (always 0 after a reset)
     *   PASS_END:   a = pass index, b = pc at exit (the halt/leave position)
     *   FAULT:      a = pc at the faulting instruction, b = the D47 error code */
    odi_u32 a;
    odi_u32 b;
} odi_ring_record;

/* The ring: fixed storage, a write count, a wrap index, and a loss counter. */
typedef struct odi_ring {
    odi_ring_record *records;
    odi_u32 capacity;
    odi_u32 head;      /* next slot to write */
    odi_u32 written;   /* total writes, used to derive `seq` */
    odi_u32 dropped;   /* writes that overwrote an unconsumed record */
} odi_ring;

/* Binds `storage` (capacity records) to `ring` and zeroes it. */
void odi_ring_init(odi_ring *ring, odi_ring_record *storage, odi_u32 capacity);

/* Appends one record. O(1), never blocks, never allocates. */
void odi_ring_write(odi_ring *ring, odi_u8 kind, odi_u32 a, odi_u32 b);

/* Copies the surviving records, oldest first, into `out` (at most `max`). Returns the
 * number copied. Records whose sequence is zero or non-increasing are discarded as torn
 * (the LTTng rule); gaps caused by overwrite appear as a sequence jump the reader can see
 * by comparing adjacent `seq` values. */
odi_u32 odi_ring_snapshot(const odi_ring *ring, odi_ring_record *out, odi_u32 max);

/* Runs one pass and records its boundaries and any fault. `ring` may be NULL: a pass
 * without observability costs nothing. Declared here, not in bc.h, because it is the
 * observability face rather than the VM API. */
odi_u8 odi_sched_run_pass_traced(odi_vm_ctx *ctx, odi_u32 *now_us, odi_u32 budget_us,
                                 odi_ring *ring, odi_u32 pass_index);

/* Total writes so far, and how many overwrote an unconsumed record. */
odi_u32 odi_ring_written(const odi_ring *ring);
odi_u32 odi_ring_dropped(const odi_ring *ring);

#ifdef __cplusplus
}
#endif

#endif /* OPENDIADS_RING_H */