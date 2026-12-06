// gpcpp_wasm.cpp — Emscripten bindings for the gpcpp JSON API.
// JS side: Module.ccall('gpc_api', 'string', ['string'], [json]) -> json.
#include "gpcpp/gpcpp_api.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

extern "C" {
EMSCRIPTEN_KEEPALIVE
const char* gpc_api(const char* requestJson) {
    static std::string result;
    result = gpcpp::apiHandle(requestJson ? requestJson : "");
    return result.c_str();
}
}
#endif
