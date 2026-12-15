# ports/sylixos

Planned, empty. Defined by D103 item 5: the four shim functions (D24) plus the task switch, whose shape is chosen by measurement when a SylixOS target exists. Its full README is scheduled in the main repo's phase-1 plan for the first port that paces ticks on SylixOS. This file exists so the directory survives a clone.

The D24 platform shim directory. Content lands when this port's work starts (compile-time-selected,
never a function-pointer table). See the main repo's docs/modules/runtime/source-layout.md.

## Why this port is one level deep (D75)

The depth of a port directory follows one rule: a port is as deep as the number of things
nothing else decides for it. `sylixos` calls SylixOS's API, so it has already chosen the architecture
and the compiler -- there is nothing left to name in the path.

The bare-metal port is the exception and carries three levels
(`ports/arm-cm/none/gnu/`), because nothing stands behind it.
