/* OpenDIADS-RTE -- the D35 ring tests (monotonic sequence, overwrite loss counting,
 * tear discard, snapshot ordering).
 *
 * D35 places these assertions RTE-side, not in golden frames: the ring is diagnostic
 * machinery, not program behaviour.
 *
 * Sabotage that reddens this: write `seq` after the payload fields, or make the snapshot
 * ignore the increasing-sequence rule.
 */
#include <stdio.h>
#include <string.h>

#include "opendiads_ring.h"

#define CAP 4

static int failures;

static void check(int cond, const char *what)
{
    if (!cond) {
        printf("FAIL %s\n", what);
        failures++;
    } else {
        printf("pass %s\n", what);
    }
}

int main(void)
{
    odi_ring_record storage[CAP];
    odi_ring_record snap[CAP];
    odi_ring ring;
    odi_u32 n;
    odi_u32 i;

    /* 1. Empty ring: nothing to snapshot, counters at zero. */
    odi_ring_init(&ring, storage, CAP);
    n = odi_ring_snapshot(&ring, snap, CAP);
    check(n == 0, "empty ring yields no records");
    check(odi_ring_written(&ring) == 0, "written starts at zero");
    check(odi_ring_dropped(&ring) == 0, "dropped starts at zero");

    /* 2. Sequences are monotonically increasing from 1. */
    for (i = 0; i < CAP; i++) {
        odi_ring_write(&ring, ODI_RING_PASS_BEGIN, i, i * 10);
    }
    n = odi_ring_snapshot(&ring, snap, CAP);
    check(n == CAP, "a full-by-exactly-capacity ring snapshots every record");
    for (i = 0; i < n; i++) {
        check(snap[i].seq == i + 1, "sequence starts at 1 and increments by one");
    }
    check(odi_ring_written(&ring) == CAP, "written counts every write");

    /* 3. Overwrite: one more write recycles the oldest slot and counts a drop. */
    odi_ring_write(&ring, ODI_RING_PASS_END, 99, 0);
    check(odi_ring_dropped(&ring) == 1, "overwriting an unconsumed record counts a drop");
    check(odi_ring_written(&ring) == CAP + 1, "written still counts every write");
    n = odi_ring_snapshot(&ring, snap, CAP);
    check(n == CAP, "the ring still holds capacity records");
    /* The surviving window starts at seq 2 and ends at seq 5. */
    check(snap[0].seq == 2, "the oldest surviving record is seq 2");
    check(snap[n - 1].seq == CAP + 1, "the newest record is the last write");

    /* 4. Ordering is chronological, not wrap order: seq must ascend across the wrap. */
    for (i = 1; i < n; i++) {
        check(snap[i].seq > snap[i - 1].seq, "snapshot is chronological across the wrap");
    }

    /* 5. Tear discard: a slot whose seq is zero is skipped, not reported as record 0. */
    odi_ring_init(&ring, storage, CAP);
    odi_ring_write(&ring, ODI_RING_PASS_BEGIN, 1, 0);
    storage[2].seq = 0;              /* simulate an unwritten/recycled slot */
    storage[2].kind = ODI_RING_FAULT;
    storage[2].a = 0xDEAD;
    n = odi_ring_snapshot(&ring, snap, CAP);
    check(n == 1, "a zero-sequence slot is discarded");
    check(snap[0].a == 1, "the surviving record is the written one");

    /* 6. Snapshot honours the caller's buffer bound. */
    odi_ring_init(&ring, storage, CAP);
    for (i = 0; i < CAP; i++) {
        odi_ring_write(&ring, ODI_RING_PASS_BEGIN, i, 0);
    }
    n = odi_ring_snapshot(&ring, snap, 2);
    check(n == 2, "a smaller output buffer caps the snapshot");

    /* 7. NULL safety: a run without observability must not crash. */
    n = odi_ring_snapshot(NULL, snap, CAP);
    check(n == 0, "a NULL ring snapshots nothing");
    odi_ring_write(NULL, ODI_RING_PASS_BEGIN, 0, 0);
    check(odi_ring_written(NULL) == 0, "a NULL ring reports zero written");

    printf("\nring tests: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}