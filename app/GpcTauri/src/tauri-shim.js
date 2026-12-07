// tauri-shim.js — makes the existing WebView2 bridge work under Tauri WITHOUT
// touching GPC_TwoModule.html.
//
// The page calls `window.chrome.webview.postMessage({id,cmd,payload})` and
// listens for a `message` event carrying `{id,ok,data,error}`. We provide a
// drop-in `window.chrome.webview` that routes postMessage to the Rust
// `host_call` command via Tauri IPC, then re-emits the reply as a `message`
// event so the page's existing receive loop resolves its promise unchanged.

(function () {
  function install() {
    if (!window.__TAURI__ || !window.__TAURI__.core || !window.__TAURI__.core.invoke) {
      // Tauri globals not ready yet — retry shortly.
      setTimeout(install, 20);
      return;
    }
    if (window.chrome && window.chrome.webview && window.chrome.webview.__tauriShim) {
      return; // already installed
    }

    var listeners = [];
    var webview = {
      __tauriShim: true,
      postMessage: function (msg) {
        // Fire-and-forget into Rust; deliver the reply as a 'message' event.
        window.__TAURI__.core.invoke('host_call', { req: msg }).then(function (resp) {
          var ev;
          try { ev = new MessageEvent('message', { data: resp }); }
          catch (e) { ev = { data: resp, type: 'message' }; }
          for (var i = 0; i < listeners.length; i++) {
            try { listeners[i](ev); } catch (e) {}
          }
        }).catch(function (err) {
          var resp = { id: (msg && msg.id) || 0, ok: false, data: '{}', error: String(err) };
          var ev;
          try { ev = new MessageEvent('message', { data: resp }); }
          catch (e) { ev = { data: resp, type: 'message' }; }
          for (var i = 0; i < listeners.length; i++) {
            try { listeners[i](ev); } catch (e) {}
          }
        });
      },
      addEventListener: function (type, fn) {
        if (type === 'message' && typeof fn === 'function') listeners.push(fn);
      },
      removeEventListener: function (type, fn) {
        if (type === 'message') {
          var i = listeners.indexOf(fn);
          if (i >= 0) listeners.splice(i, 1);
        }
      }
    };

    window.chrome = window.chrome || {};
    window.chrome.webview = webview;
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', install);
  }
  install();
})();
