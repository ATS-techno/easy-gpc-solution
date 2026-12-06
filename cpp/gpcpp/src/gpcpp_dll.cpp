// gpcpp_dll.cpp — C ABI wrapper around the gpcpp core.
//
// The desktop application (GpcWorkstation.exe) loads this DLL and talks to it
// with plain ANSI strings, so the whole GPC engine (peak picking, calibration,
// slice moments, system suitability) and the SQLite store run natively in C++.
//
//   const char* gpc_api(const char* requestJson) -> JSON answer (static buffer)
//   void        gpc_db_close()
//
// The returned pointer stays valid until the next call on the same thread.
#include "gpcpp/gpcpp_api.h"

#ifndef __EMSCRIPTEN__
#include "gpcpp/gpcpp_db.h"
#endif

#include <string>

#if defined(_WIN32)
#define GPCPP_API extern "C" __declspec(dllexport)
#else
#define GPCPP_API extern "C" __attribute__((visibility("default")))
#endif

namespace {
thread_local std::string g_buffer;
}

GPCPP_API const char* gpc_api(const char* request) {
    g_buffer = gpcpp::apiHandle(request ? request : "{}");
    return g_buffer.c_str();
}

GPCPP_API void gpc_db_close() {
#ifndef __EMSCRIPTEN__
    gpcpp::dbClose();
#endif
}

GPCPP_API const char* gpc_version() { return "gpcpp 1"; }
