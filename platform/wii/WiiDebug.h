#pragma once
// Wii boot diagnostics (ours): markers with free memory on the debug UART (Dolphin's OSREPORT log) and a terminate hook
// that says why the game stopped (an exception such as std::bad_alloc), since a crash on the Wii otherwise leaves nothing.
#ifdef __WII__
#include <malloc.h>
#include <ogc/system.h>
#include <exception>
#include <cstdlib>
#include <typeinfo>
#include <cxxabi.h>

namespace mvr::wii {

inline void mark(const char* what) {
    const struct mallinfo mi = mallinfo();
    const unsigned mem1 = static_cast<unsigned>(static_cast<char*>(SYS_GetArena1Hi()) - static_cast<char*>(SYS_GetArena1Lo()));
    const unsigned mem2 = static_cast<unsigned>(static_cast<char*>(SYS_GetArena2Hi()) - static_cast<char*>(SYS_GetArena2Lo()));
    SYS_Report("MVR: %s (heap used %u KB, arena free MEM1 %u KB MEM2 %u KB)\n", what, static_cast<unsigned>(mi.uordblks / 1024),
               mem1 / 1024, mem2 / 1024);
}

inline void installTerminateHook() {
    std::set_terminate([] {
        const char* why = "unknown";
        if (std::exception_ptr e = std::current_exception()) {
            try {
                std::rethrow_exception(e);
            } catch (const std::exception& ex) {
                SYS_Report("MVR: terminate: %s: %s\n", typeid(ex).name(), ex.what());
                why = nullptr;
            } catch (...) {
            }
        }
        if (why) {
            const std::type_info* t = abi::__cxa_current_exception_type();
            SYS_Report("MVR: terminate (%s, exception type %s)\n", why, t ? t->name() : "none: no exception active");
        }
        mark("at terminate");
        std::abort();
    });
}

}  // namespace mvr::wii
#endif
