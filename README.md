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

P0 is complete and the repository builds and runs on a host and, under Renode, on a
Cortex-M3. From the repository root:

```bash
bash check.sh                                       # strict C89, goldens, host over the shim, ring, the D127 clock under Renode
```

## License

MIT (see LICENSE). The C API surface (`opendiads_bc.h`) is the frozen contract --
consumers link freely, including commercial firmware.

## Status

Skeleton push (S-1). See the main repo's status for phase state.
