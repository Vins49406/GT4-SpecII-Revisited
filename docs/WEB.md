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

## Measured, 2026-12-29

The CI build of commit fa32ed98 in headless Chromium at 1280 x 633, MSAA 4x, on a laptop with an i7-8565U and UHD 620 graphics that
also ran the race's two game copies and the relay. Tsukuba, two NSX-R '02, the page and the bridge on the same computer; one run
of each. Times are from the opening of the page, the disc picked at once.

| | First visit | Second visit (browser cache kept) |
|---|---|---|
| Disc open | 8.8 s | 6.5 s |
| Race on screen | about 24 s | about 15 s |
| Smooth | about 40 s | about 20 s |

- Then mostly 45 to 60 frames a second, longest frame of a second 17 to 50 ms; some cameras 25 to 30. A shader's first use can
  stall a frame (250 ms seen).
- Memory: 637 MB of WebAssembly heap, about 800 to 870 MB for the browser's page process.
- Download: `gt4r.wasm` 28.5 MB (about 8 MB compressed), `gt4r.js` 0.3 MB. Nothing of the disc leaves the computer.
- Also seen working: a race taken up in the middle, a restart of the bridge during the race, the finish and the results. No
  WebGL error in a run with `gldebug=1`.

## What does not work yet

- The page stands still while it loads: disc reads, the course's models, the shaders and the catch-up with the race's clock (up
  to 7 s of steps in one frame) all run on the page's main thread.
- Mod cars and mod courses: the mod server is not reached from a page. Not tried.
- Hosting, joining, the lobby list, the update check: no UDP in a page. Its LAN search still tries, and fills the browser's console with failed
  `ws://127.0.0.1:4764x` and `ws://255.255.255.255:4764x` connections; harmless.
- A tab in the background stops drawing, and catches up when it is seen again.
- Not tried: sound, touch and phones, Firefox and Safari, other courses, more than two cars, rain and night, the public relay,
  discs other than Spec II v1.10.
