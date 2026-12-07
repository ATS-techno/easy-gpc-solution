// FFI bindings to the native gpcpp core (C ABI from gpcpp_dll.cpp).
//
//   const char* gpc_api(const char* requestJson) -> JSON answer (thread-local buffer)
//   void        gpc_db_close()
//   const char* gpc_version()
//
// The returned pointer is valid until the next call on the same thread, so we
// copy it into a Rust String immediately.

use std::ffi::{c_char, CStr};

unsafe extern "C" {
    fn gpc_api(request: *const c_char) -> *const c_char;
    fn gpc_db_close();
    fn gpc_version() -> *const c_char;
}

/// Send one JSON request to the core and return the JSON answer.
pub fn call(request: &str) -> String {
    let req = std::ffi::CString::new(request).unwrap_or_else(|_| std::ffi::CString::new("{}").unwrap());
    unsafe {
        let ptr = gpc_api(req.as_ptr());
        if ptr.is_null() {
            return "{\"ok\":false,\"error\":\"gpc_api returned null\"}".to_string();
        }
        CStr::from_ptr(ptr).to_string_lossy().into_owned()
    }
}

/// Close the open database (called on app exit).
pub fn db_close() {
    unsafe { gpc_db_close() }
}

/// Core version string.
pub fn version() -> String {
    unsafe {
        let ptr = gpc_version();
        if ptr.is_null() {
            return "gpcpp".to_string();
        }
        CStr::from_ptr(ptr).to_string_lossy().into_owned()
    }
}
