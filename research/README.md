# Historical reverse engineering

These are evidence from tasks 2623–2625, before upstream source was found. The
supported API, toolchain, builder and memory layout are now those in `~/code/open-xy`.
The old headers, generated kit, de-minified app, build tools and golden tests were
removed because upstream supplies their maintained implementations. Git retains them
at `35b5dbb`. Nothing in this directory is included in the personal kit.

Retained: `upstream/` is the dated website snapshot, `docs/` holds recon, the old ABI
and symbol map, `toolchain/` holds the source-build recipe, `reference/` the reconstructed
FM voice, and `testsaw/` the old ABI proof. Historical relative links/commands in these
archives refer to the original tree at `35b5dbb`, not today's layout.

Findings to carry forward or verify against upstream:

- The OS allocates **27 voice objects**, with slot indexes 0–26; this is distinct
  from the advertised 24 sounding voices. Evidence: `docs/abi.md`, allocator at
  `0x8D51BB10`. Do not copy its obsolete memory budget or identity reservations.
- Blackfin+ 32×32 fractional multiply and rounding/saturation semantics matter
  for bit-exact rendering. The stock GNU simulator lacks parts of the BF70x ISA;
  host/WASM agreement alone does not prove native agreement.
- The simulator/Blackfin gaps and instruction decoder work continue in xyemu.
  Task 2636 is preserved at `6c3e05b` on `task/2636`, with its worktree at
  `~/.brain-worktrees/xyboy-task-2636`. Reuse its ISS; adapt its old kit/SDK bindings
  to upstream rather than restoring the superseded SDK.
- Task 2626 screen reconstruction is preserved at `1e859b5` on `task/2626` and
  `~/.brain-worktrees/xyboy-task-2626`. Upstream display APIs supersede that SDK.

Both suspended worktrees were clean when foundation task 2641 began; their WIP
had already been committed. No empty WIP commits were needed. `NOTICE` at the
repository root retains the original third-party notices for the snapshot.
