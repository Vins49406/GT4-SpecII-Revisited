# The game in a web browser

A test build of the game as WebAssembly, to watch an online race in 3D on a web page: the visitor's own disc image, read in the
browser and never uploaded, and the race's messages over a WebSocket. It is not released and not on any website.

## Building

GitHub Actions only: the workflow `web` (`.github/workflows/web.yml`), by a push to the branch `web-spectate` or by hand. Its
artifact `gt4r-web-test` holds `index.html`, `gt4r.js` and `gt4r.wasm`, which go in one folder.

## Trying it on one computer

```bash
python3 web/serve.py --build <the artifact's folder>        # the page, http://localhost:8080/
watchbridge -relay <relay host:port> -origins localhost:8080  # GT-Mod-Manager's server/cmd/watchbridge, ws://127.0.0.1:8081
```

Then `http://localhost:8080/?watch=<CODE>&bridge=ws://127.0.0.1:8081/api/v1/watch/raw/` in a Chromium-based browser, and the
same disc image as the race's players. The page's options are at the top of its script (`web/index.html`): `stats=1` shows the
frames a second and the memory, `gldebug=1` logs WebGL errors, `args=` adds command-line options.

A server that hosts it must send `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`
(threads need them) over HTTPS.

## What differs from the other builds

| | |
|---|---|
| Disc | opened by URL (`blob:` for a picked file) and read in 1 MiB ranges as the game asks: the engine's `base/web_file.cpp`, added by `patches/engine/zzzzzzzz-web.patch` |
| Graphics | the OpenGL ES 3.0 renderer, which Emscripten maps onto WebGL2; WebGL is the main thread's alone |
| Network | no UDP. `net/watch_socket.*` carries a spectator's datagrams: a UDP socket elsewhere, here a WebSocket to `Module.watchBridge` + the lobby's code, one binary message a datagram. Hosting, joining, the lobby list and the update check do not work |
| Settings | SDL's user folder, kept in the browser's IndexedDB |

The bridge (`server/internal/watch/raw.go` in GT-Mod-Manager) is one spectator of the relay's for all the pages that watch a race:
it reads only the version and the missing card parts out of a page's requests and asks the relay itself, so a page cannot
make it send anything else. See `docs/specs/spectate.md` for the messages.
