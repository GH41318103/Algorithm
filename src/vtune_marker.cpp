// VTune 標記的實作。依編譯選項選用真正的標記，或什麼都不做的版本。
#include "vtune_marker.h"

#ifdef BENCHMARK_WITH_VTUNE_ITT

#include <ittnotify.h>

namespace {
// domain 是標記的分組名稱，整個程式共用一個，第一次使用時建立。
__itt_domain* domain() {
    static __itt_domain* instance = __itt_domain_create("AlgorithmBenchmark");
    return instance;
}
}  // namespace

VtuneTask::VtuneTask(const std::string& name) {
    __itt_task_begin(domain(), __itt_null, __itt_null, __itt_string_handle_create(name.c_str()));
}

VtuneTask::~VtuneTask() { __itt_task_end(domain()); }

bool VtuneTask::enabled() { return true; }

#else

VtuneTask::VtuneTask(const std::string&) {}
VtuneTask::~VtuneTask() = default;
bool VtuneTask::enabled() { return false; }

#endif
