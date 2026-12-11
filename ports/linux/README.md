# ports/linux

The D24 platform shim directory. Content lands P1+ (compile-time-selected, never a
function-pointer table). See the main repo's docs/modules/runtime/source-layout.md.

## Why this port is one level deep (D75)

The depth of a port directory follows one rule: a port is as deep as the number of things
nothing else decides for it. `linux` calls the POSIX and Linux APIs, so those APIs have already chosen the architecture
and the compiler -- there is nothing left to name in the path.

The bare-metal port is the exception and carries three levels
(`ports/arm-cm/none/gnu/`), because nothing stands behind it.
