# Profile memory ownership, 12 November 2026

The full group feature needs more saved per-member data. Fixed internal-RAM copies of the entire profile would grow with that data and compete with display and Ethernet buffers. Configuration/UI owner objects and temporary profile copies now use bounded, zero-initialized PSRAM allocation. Allocation failure does not fall back to internal RAM. Lifetime owner allocations are checked before use; temporary copies retain their existing cleanup. The LVGL pool remains at 96 KiB.

The pinned SDK build succeeds. Its static DRAM BSS falls from 79,280 bytes on release 64 to 29,336 bytes on this candidate, a 49,944-byte reduction. These are linker-map sizes, not measured runtime heap or a hardware performance claim.

An inverse text comparison restores the prior main module exactly after reversing the ownership/access changes and allocator setup. The native fixture's prior assertions also match exactly after reversing pointer access notation. No action callback, timing predicate or test assertion is changed by this move.

The full protocol and native host suites pass. The new allocator fixture covers size bounds, zero initialization, PSRAM exhaustion and exact capabilities without internal fallback. Native mode and Colour retention minima remain unchanged.

The unexecuted SDK build, map and inverse-comparison record are preserved in `.local/full-parity-20261112-015009/memory-build65-snapshot/`. This is preparation for group execution, not completion of the full feature or a flashed release. Runtime PSRAM behavior and the final larger profile still require validation. The physical panel remains on release 64. Controller gates and GitHub push remain pending.
