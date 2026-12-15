# ports/posix

Planned, empty. The one port that is not one operating system: a portable POSIX shim that the Linux port could share its clock and sleep code with. No ruling beyond D24's four shim functions and D75's one-level layout. This file exists so the directory survives a clone.

The D24 platform shim directory. Content lands when this port's work starts (compile-time-selected,
never a function-pointer table). See the main repo's docs/modules/runtime/source-layout.md.

## Why this port is one level deep (D75)

The depth of a port directory follows one rule: a port is as deep as the number of things
nothing else decides for it. `posix` calls the POSIX API, so it has already chosen the architecture
and the compiler -- there is nothing left to name in the path.

The bare-metal port is the exception and carries three levels
(`ports/arm-cm/none/gnu/`), because nothing stands behind it.
