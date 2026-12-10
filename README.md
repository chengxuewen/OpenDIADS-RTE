# OpenDIADS-RTE — the C89 runtime core

> The OpenDIADS runtime core: a freestanding C89 register VM executing the OpenDIADS
> bytecode contract. One program, simulator and steel.

This repository holds the C89 core only (VM, scheduler skeleton, HAL array backend,
assembler, goldens). The toolchain, host extensions, and all design documentation live
in the main repository -- start there:

- Bytecode contract (normative): `OpenDIADS/docs/contracts/opendiads-bc.md`
- Architecture: `OpenDIADS/docs/architecture.md`
- Plan of record for this repo's build: `OpenDIADS/docs/plans/rte-phase1/PLAN.md`

## Quick start

Nothing runnable exists yet at first push -- the P0 vertical slice lands batch by
batch (see the plan of record above). When P0 completes:

```bash
mkdir build && cd build && cmake .. && ctest     # four goldens + negative set
```

## License

MIT (see LICENSE). The C API surface (`opendiads_bc.h`) is the frozen contract --
consumers link freely, including commercial firmware.

## Status

Skeleton push (S-1). See the main repo's status for phase state.
