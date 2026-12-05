This directory holds locally justified patches applied by build-linux.sh.

The upstream kit profile says "+ toolchain/gcc patches", but the public site
snapshot contains no GCC patch sources or original machine C/C++ sources. Do not
invent provenance or claim our recipe reproduces that unpublished patchset.
Compatibility is established by compiling fixtures, checking the exact version
comment and ABI, and using the browser validator/linker on actual output.

Record each patch's observed failure and scope here if one becomes necessary.

Task 2624 result: zero patches required to build with host GCC 12.2 on Bookworm,
compile the supported fixture, reproduce the tiny upstream leaf byte-for-byte,
and pass both isolated-helper and complete-kit browser links. The material
codegen adjustment was `-fomit-frame-pointer`, recorded in flags.mk.
