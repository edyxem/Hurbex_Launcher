#pragma once
// Memory and CPU used by the Hurbex process itself, read from Windows.
// Used by the benchmark (hurbex.exe --demo --bench) to check the budgets of AGENTS.md.

#include <cstdint>

namespace hurbex {

struct ProcessSnapshot {
    std::uint64_t workingSetBytes = 0;     // RAM really in use now ("Memory" column of the Task Manager)
    std::uint64_t peakWorkingSetBytes = 0; // highest working set since the start
    std::uint64_t privateBytes = 0;        // memory reserved for Hurbex only (commit charge)
    // Processor cycles used by all the threads since the start, and the processor's clock at the same
    // moment, in the same unit. (GetProcessTimes counts whole ticks of 15.6 ms: short work repeated
    // at each frame falls between them, and the same work was given as 10 % or 18 %.)
    std::uint64_t cpuCycles = 0;
    std::uint64_t clockCycles = 0;
};

// Share of one processor used between two snapshots: 1.0 = one core busy all the time.
[[nodiscard]] double coreShare(const ProcessSnapshot& from, const ProcessSnapshot& to);

[[nodiscard]] ProcessSnapshot currentProcessSnapshot();

// Number of logical processors: CPU % of the Task Manager = CPU time / (wall time × this number).
[[nodiscard]] unsigned logicalProcessorCount();

// Refresh rate of the main screen in Hz (60 if Windows does not say).
[[nodiscard]] int screenRefreshRate();

} // namespace hurbex
