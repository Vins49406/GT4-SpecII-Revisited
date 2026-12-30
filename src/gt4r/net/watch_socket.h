#pragma once

// How a spectator's datagrams reach the relay server (spectate.h). A computer or phone: a UDP socket. A web page has none: there
// a WebSocket to a bridge beside the relay (docs/WEB.md), a binary message a datagram, the same bytes either way.

#include "gt4r/base/types.h"
#include "net/socket.h"

#include <string>

namespace gt4r::net {

class WatchSocket {
public:
    WatchSocket() = default;
    ~WatchSocket() { close(); }
    WatchSocket(const WatchSocket&) = delete;
    WatchSocket& operator=(const WatchSocket&) = delete;

    // `code`: the lobby's (the bridge has an address for each). False: `why`.
    bool open(const std::string& server, const std::string& code, std::string* why);
    void close();
    bool is_open() const;
    void send(ByteSpan data);
    // Bytes received from the server; 0: nothing waiting.
    size_t receive(u8* buf, size_t cap);

private:
#if defined(__EMSCRIPTEN__)
    int id_ = 0; // the page's socket (0: none)
#else
    gt3r::net::UdpSocket socket_;
    gt3r::net::Address server_;
#endif
};

} // namespace gt4r::net
