// gpcpp_api.h — JSON API layer shared by the CLI and the WASM build.
// One request in (JSON string), one response out (JSON string).
// Contract is documented in web/README.md and mirrored by gpc_core.js report().
#ifndef GPCPP_API_H
#define GPCPP_API_H

#include <string>

namespace gpcpp {

// Handles {"cmd": "...", ...}. Never throws: errors come back as
// {"ok":false,"error":"..."} (response always starts with {"ok":true} or
// {"ok":false}).
std::string apiHandle(const std::string& requestJson);

// Convenience for embedding the core into a page: the full apiHandle() JS glue
// as source text (compiled in from web/gpcpp_api.js).
const char* apiSource();

} // namespace gpcpp

#endif // GPCPP_API_H
