#include "hurbex/adapters/ProcessStats.h"

#include <windows.h>
// psapi.h after windows.h (it needs its types). K32GetProcessMemoryInfo lives in kernel32: no extra library.
#include <psapi.h>

#include <intrin.h> // __rdtsc: the clock of the processor

namespace hurbex {

ProcessSnapshot currentProcessSnapshot() {
    ProcessSnapshot snapshot;
    PROCESS_MEMORY_COUNTERS_EX memory{};
    memory.cb = sizeof(memory);
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                                sizeof(memory)) != FALSE) {
        snapshot.workingSetBytes = memory.WorkingSetSize;
        snapshot.peakWorkingSetBytes = memory.PeakWorkingSetSize;
        snapshot.privateBytes = memory.PrivateUsage;
    }
    ULONG64 cycles = 0;
    if (QueryProcessCycleTime(GetCurrentProcess(), &cycles) != FALSE) {
        snapshot.cpuCycles = cycles;
    }
    snapshot.clockCycles = __rdtsc();
    return snapshot;
}

double coreShare(const ProcessSnapshot& from, const ProcessSnapshot& to) {
    return to.clockCycles > from.clockCycles
               ? static_cast<double>(to.cpuCycles - from.cpuCycles) / static_cast<double>(to.clockCycles - from.clockCycles)
               : 0.0;
}

unsigned logicalProcessorCount() {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    return info.dwNumberOfProcessors > 0 ? info.dwNumberOfProcessors : 1U;
}

int screenRefreshRate() {
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) != FALSE && mode.dmDisplayFrequency > 1) {
        return static_cast<int>(mode.dmDisplayFrequency);
    }
    return 60;
}

} // namespace hurbex
