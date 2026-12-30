#include "gt4r/net/watch_socket.h"

#include "net/protocol.h"
#include "net/rendezvous.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace gt4r::net {

#if defined(__EMSCRIPTEN__)

// The page names the bridge: Module.watchBridge, "wss://host/path/" (the lobby's code comes after it). A WebSocket belongs to the
// thread that made it; the spectator is only used on the page's main thread. Messages that come while the game loads wait
// in the browser. A bridge that drops the connection is tried again every two seconds: Spectator says when it has been silent
// too long.
// clang-format off
EM_JS(int, gt4r_watch_open, (const char* code), {
    const base = Module['watchBridge'];
    if (!base) return 0;
    const all = Module['gt4rWatch'] || (Module['gt4rWatch'] = { next: 1, sockets: new Map() });
    const s = { queue: [], ws: null, closed: false };
    const url = base + UTF8ToString(code);
    const connect = () => {
        if (s.closed) return;
        let ws;
        try { ws = new WebSocket(url); } catch (e) { console.warn('Watch bridge: ' + e); return; }
        s.ws = ws;
        ws.binaryType = 'arraybuffer';
        ws.onmessage = (e) => {
            if (!(e.data instanceof ArrayBuffer)) return;
            if (s.queue.length >= 2048) s.queue.shift();
            s.queue.push(new Uint8Array(e.data));
        };
        ws.onclose = () => { if (!s.closed) setTimeout(connect, 2000); };
    };
    connect();
    const id = all.next++;
    all.sockets.set(id, s);
    return id;
});

EM_JS(void, gt4r_watch_close, (int id), {
    const all = Module['gt4rWatch'], s = all && all.sockets.get(id);
    if (!s) return;
    s.closed = true;
    if (s.ws) s.ws.close();
    all.sockets.delete(id);
});

EM_JS(void, gt4r_watch_send, (int id, const unsigned char* data, int size), {
    const all = Module['gt4rWatch'], s = all && all.sockets.get(id);
    // (slice: a copy, as a view of shared memory may not be sent)
    if (s && s.ws && s.ws.readyState === 1) s.ws.send(HEAPU8.slice(data, data + size));
});

EM_JS(int, gt4r_watch_receive, (int id, unsigned char* out, int cap), {
    const all = Module['gt4rWatch'], s = all && all.sockets.get(id);
    while (s && s.queue.length) {
        const m = s.queue.shift();
        if (!m.length || m.length > cap) continue;
        HEAPU8.set(m, out);
        return m.length;
    }
    return 0;
});
// clang-format on

bool WatchSocket::open(const std::string&, const std::string& code, std::string* why) {
    close();
    id_ = gt4r_watch_open(code.c_str());
    if (!id_ && why) *why = "this page has no connection for online races";
    return id_ != 0;
}
void WatchSocket::close() {
    if (id_) gt4r_watch_close(id_);
    id_ = 0;
}
bool WatchSocket::is_open() const { return id_ != 0; }
void WatchSocket::send(ByteSpan data) {
    if (id_) gt4r_watch_send(id_, data.data(), int(data.size()));
}
size_t WatchSocket::receive(u8* buf, size_t cap) { return id_ ? size_t(gt4r_watch_receive(id_, buf, int(cap))) : 0; }

#else

namespace rv = gt3r::net;

bool WatchSocket::open(const std::string& server, const std::string&, std::string* why) {
    close();
    if (!rv::resolve(server, rv::kDefaultRelayPort, server_, why) || !socket_.open_for(server_, why)) return false;
    socket_.set_buffers(256 * 1024); // (a race's loading leaves it unread for a while)
    return true;
}
void WatchSocket::close() { socket_.close(); }
bool WatchSocket::is_open() const { return socket_.is_open(); }
void WatchSocket::send(ByteSpan data) { socket_.send_to(server_, data); }
size_t WatchSocket::receive(u8* buf, size_t cap) {
    rv::Address from;
    while (const size_t n = socket_.recv_from(from, buf, cap))
        if (from == server_) return n;
    return 0;
}

#endif

} // namespace gt4r::net
