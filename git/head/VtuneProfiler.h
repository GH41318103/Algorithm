#pragma once

#ifdef BENCHMARK_WITH_VTUNE_ITT
#include <ittnotify.h>
#endif

namespace benchmark {

class ScopedVtuneTask {
public:
#ifdef BENCHMARK_WITH_VTUNE_ITT
    explicit ScopedVtuneTask(const char* name) : domain_(getDomain()) {
        __itt_task_begin(
            domain_,
            __itt_null,
            __itt_null,
            __itt_string_handle_create(name)
        );
    }

    ~ScopedVtuneTask() {
        __itt_task_end(domain_);
    }

    ScopedVtuneTask(const ScopedVtuneTask&) = delete;
    ScopedVtuneTask& operator=(const ScopedVtuneTask&) = delete;

private:
    static __itt_domain* getDomain() {
        static __itt_domain* domain = __itt_domain_create("ALGORITHMS.Benchmark");
        return domain;
    }

    __itt_domain* domain_;
#else
    explicit ScopedVtuneTask(const char*) noexcept {}
#endif
};

} // namespace benchmark
