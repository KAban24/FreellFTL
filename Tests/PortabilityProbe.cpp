#include "types.hpp"
#include "sys.hpp"
#include "memory.hpp"
#include "core/vector.hpp"
#include "core/string.hpp"
#include "core/hash_map.hpp"
#include "core/ring_buffer.hpp"
#include "core/clock.hpp"
#include "algorithms.hpp"
#include "random.hpp"
#include "time.hpp"
#include "math/math.hpp"
#include "entry.hpp"

using namespace ftl;

#if defined(__linux__)
static_assert(ftl::sys::kEAGAIN == 11 && ftl::sys::kEINPROGRESS == 115 &&
                  ftl::sys::kECONNREFUSED == 111 &&
                  ftl::sys::kEADDRINUSE == 98 &&
                  ftl::sys::kETIMEDOUT == 110 &&
                  ftl::sys::kEOPNOTSUPP == 95,
              "Linux errno ABI mismatch");
#elif defined(__APPLE__)
static_assert(ftl::sys::kEAGAIN == 35 && ftl::sys::kEINPROGRESS == 36 &&
                  ftl::sys::kECONNREFUSED == 61 &&
                  ftl::sys::kEADDRINUSE == 48 &&
                  ftl::sys::kETIMEDOUT == 60 && ftl::sys::kENOTEMPTY == 66,
              "Darwin errno ABI mismatch");
#elif defined(__EMSCRIPTEN__)
static_assert(ftl::sys::kEAGAIN == 6 && ftl::sys::kEWOULDBLOCK == 6 &&
                  ftl::sys::kEDEADLK == 16 && ftl::sys::kEDEADLOCK == 16 &&
                  ftl::sys::kENOTEMPTY == 55 && ftl::sys::kENOTSOCK == 57 &&
                  ftl::sys::kEOPNOTSUPP == 138 &&
                  ftl::sys::kENOTSUP == 138 && ftl::sys::kEADDRINUSE == 3 &&
                  ftl::sys::kETIMEDOUT == 73 &&
                  ftl::sys::kECONNREFUSED == 14 &&
                  ftl::sys::kEINPROGRESS == 26 && ftl::sys::kENODATA == 116 &&
                  ftl::sys::kETIME == 117 &&
                  ftl::sys::kESOCKTNOSUPPORT == 137 &&
                  ftl::sys::kEPFNOSUPPORT == 139 &&
                  ftl::sys::kESHUTDOWN == 140 &&
                  ftl::sys::kETOOMANYREFS == 141 &&
                  ftl::sys::kEHOSTDOWN == 142 && ftl::sys::kEDQUOT == 19 &&
                  ftl::sys::kECANCELED == 11 &&
                  ftl::sys::kEOWNERDEAD == 62 &&
                  ftl::sys::kENOTRECOVERABLE == 56,
              "Emscripten errno ABI mismatch");
#elif defined(__WASI__) || defined(__wasi__) || defined(__wasip1__)
static_assert(ftl::sys::kEAGAIN == 6 && ftl::sys::kEWOULDBLOCK == 6 &&
                  ftl::sys::kEDEADLK == 16 && ftl::sys::kEDEADLOCK == 16 &&
                  ftl::sys::kENOTEMPTY == 55 && ftl::sys::kENOTSOCK == 57 &&
                  ftl::sys::kEOPNOTSUPP == 58 &&
                  ftl::sys::kENOTSUP == 58 && ftl::sys::kEADDRINUSE == 3 &&
                  ftl::sys::kETIMEDOUT == 73 &&
                  ftl::sys::kECONNREFUSED == 14 &&
                  ftl::sys::kEINPROGRESS == 26 && ftl::sys::kENODATA == -1 &&
                  ftl::sys::kETIME == -1 &&
                  ftl::sys::kESOCKTNOSUPPORT == -1 &&
                  ftl::sys::kEPFNOSUPPORT == -1 &&
                  ftl::sys::kESHUTDOWN == -1 &&
                  ftl::sys::kETOOMANYREFS == -1 &&
                  ftl::sys::kEHOSTDOWN == -1 && ftl::sys::kEDQUOT == 19 &&
                  ftl::sys::kECANCELED == 11 &&
                  ftl::sys::kEOWNERDEAD == 62 &&
                  ftl::sys::kENOTRECOVERABLE == 56,
              "WASI errno ABI mismatch");
#elif defined(__FreeBSD__)
static_assert(ftl::sys::kEAGAIN == 35 && ftl::sys::kEWOULDBLOCK == 35 &&
                  ftl::sys::kEDEADLK == 11 && ftl::sys::kEINPROGRESS == 36 &&
                  ftl::sys::kEADDRINUSE == 48 &&
                  ftl::sys::kETIMEDOUT == 60 &&
                  ftl::sys::kECONNREFUSED == 61 &&
                  ftl::sys::kENOTEMPTY == 66 && ftl::sys::kENOMSG == 83 &&
                  ftl::sys::kEOVERFLOW == 84 &&
                  ftl::sys::kECANCELED == 85 && ftl::sys::kEILSEQ == 86 &&
                  ftl::sys::kEBADMSG == 89 &&
                  ftl::sys::kENOTRECOVERABLE == 95 &&
                  ftl::sys::kEOWNERDEAD == 96,
              "FreeBSD errno ABI mismatch");
#elif defined(__DragonFly__)
static_assert(ftl::sys::kEAGAIN == 35 && ftl::sys::kEDEADLK == 11 &&
                  ftl::sys::kENOMSG == 83 && ftl::sys::kEOVERFLOW == 84 &&
                  ftl::sys::kECANCELED == 85 && ftl::sys::kEILSEQ == 86 &&
                  ftl::sys::kEBADMSG == 89 &&
                  ftl::sys::kENOTRECOVERABLE == 94 &&
                  ftl::sys::kEOWNERDEAD == 95,
              "DragonFly BSD errno ABI mismatch");
#elif defined(__NetBSD__)
static_assert(ftl::sys::kEAGAIN == 35 && ftl::sys::kEDEADLK == 11 &&
                  ftl::sys::kENOMSG == 83 && ftl::sys::kEOVERFLOW == 84 &&
                  ftl::sys::kEILSEQ == 85 && ftl::sys::kENOTSUP == 86 &&
                  ftl::sys::kECANCELED == 87 && ftl::sys::kEBADMSG == 88 &&
                  ftl::sys::kENODATA == 89 && ftl::sys::kETIME == 92 &&
                  ftl::sys::kEOWNERDEAD == 97 &&
                  ftl::sys::kENOTRECOVERABLE == 98,
              "NetBSD errno ABI mismatch");
#elif defined(__OpenBSD__)
static_assert(ftl::sys::kEAGAIN == 35 && ftl::sys::kEDEADLK == 11 &&
                  ftl::sys::kEILSEQ == 84 && ftl::sys::kEOVERFLOW == 87 &&
                  ftl::sys::kECANCELED == 88 && ftl::sys::kENOMSG == 90 &&
                  ftl::sys::kENOTSUP == 91 && ftl::sys::kEBADMSG == 92 &&
                  ftl::sys::kENOTRECOVERABLE == 93 &&
                  ftl::sys::kEOWNERDEAD == 94,
              "OpenBSD errno ABI mismatch");
#endif

extern "C" Uint64 FtlPortabilityProbe() {
    vector<Uint32> values;
    for (Uint32 i = 0; i < 16u; ++i) {
        if (!values.push_back(i * 2654435761u)) {
            return 0;
        }
    }
    string text("ftl-portability");
    (void)text.push_back('-');
    (void)text.append("probe");
    hashMap<string, Uint32> table;
    (void)table.insert(text, 7u);
    ringBuffer<Uint32> ring(32u);
    (void)ring.try_push(11u);
    Uint32 popped = 0;
    (void)ring.try_pop(popped);
    Uint32 sortable[8] = {7u, 3u, 5u, 1u, 8u, 2u, 6u, 4u};
    Sort(sortable, 8u);
    ftl::random<Uint32> rng(42u);
    const Uint32 roll = rng.gen(1u, 6u);
    return static_cast<Uint64>(values.size()) +
           static_cast<Uint64>(text.size()) +
           static_cast<Uint64>(table.size()) + popped + sortable[0] + roll +
           static_cast<Uint64>(time::now_ns() != 0u);
}
