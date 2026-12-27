# Online levels on each platform

The ONLINE tab, level upload / update, reports and the Options > Server test all go through one function,
`mvr::net::httpRequest()` (`engine/net/Http.h`): a blocking HTTP(S) request with timeouts that the game always calls from a worker thread.
Any failure (no network, DNS, timeout, bad TLS, no support) is status 0 with a reason, and the game shows its friendly
"Online levels coming soon: the level server is offline." text. Nothing above this function knows which platform it runs on.

| Platform | Backend | HTTPS | Status |
|---|---|---|---|
| Windows | WinHTTP (`Http.cpp`) | system certificates | tested: `mvr_online_tests`, `mvr_http_tests`, the live server |
| Android | `java.net.HttpURLConnection` through `HttpBridge.java` and JNI (`HttpAndroid.cpp`); `INTERNET` permission in the manifest | system certificates (Let's Encrypt needs Android 7.1.1 or newer) | builds; **not run on a device** |
| Wii U | wut sockets + the console's NSSL TLS stack (`HttpWiiU.cpp`), HTTP/1.1 from the shared `HttpWire.cpp` | built-in roots + the two ISRG roots in `HttpWiiUCerts.h` | builds; **not run on a console** (see below) |
| Linux / macOS | system libcurl (`HttpCurl.cpp`), with a plain-HTTP socket fallback if unavailable | system certificates | `mvr_http_tests` and `tests/https_check.py` |

## Shared wire code (`HttpWire.h/.cpp`)
URL parsing, request building (header-injection guard), and a response parser that understands Content-Length, chunked and
read-until-close replies and refuses oversized or malformed ones. It is pure code: `mvr_http_tests` feeds it canned bytes one byte at a time
and through a scripted fake transport, then runs the plain-socket backend (the same wire code the Wii U uses, minus TLS) against the real
local server and checks it matches WinHTTP answer for answer.

## Testing a device
Options > **Server** asks `<OnlineServer>/api/health` on a worker thread and shows `OK 83 ms`, `offline` or `not ready`; the line under
the list shows the URL and the reason ("no answer: ..."). Use it first on a new Android or Wii U build. If it says OK, the ONLINE tab works.

## Wii U: what is unknown
- NSSL is the console's own TLS library, with old cipher suites. `levels.antonretro.com` serves an **ECDSA P-384** Let's Encrypt chain;
  the console may not handshake with it. If Options > Server shows "TLS handshake failed", add an RSA certificate on the server
  (`certbot ... --key-type rsa`) and try again. We did not want to change the live server's certificate without a console to test with.
- `HttpWiiUCerts.h` holds ISRG Root X1 and X2 (public root certificates, exported from the Windows trust store). Compare their SHA-1
  fingerprints with https://letsencrypt.org/certificates/ before shipping.
- `SO_RCVTIMEO` is defined by hand (wut's header lacks it); if the console ignores it, a stuck request has no timeout, but it only ever
  occupies the game's one online worker thread, never the game loop.
- The network connection is made with `ACConnect()` once per run.

## Android: what is unknown
- Not run on a device. The class `com.antonretro.multiverse.HttpBridge` is loaded through the activity's class loader (a native thread
  cannot `FindClass` app classes); if the Server test says "HttpBridge class not found", that lookup is the place to look.
- Cleartext `http://` is blocked by Android 9+, which is fine: the server is https only.

## Custom servers (Beta 5)
Options > **Server** opens the server screen: the known servers (the official one first, then `servers.json` entries), **Custom address...**
(type or paste any address; `levels.example.com` becomes `https://levels.example.com`), **Test connection**, Back. The choice is saved as
`"OnlineServer"` in `config.json`, used at once by the ONLINE tab, uploads, downloads and reports, and the ONLINE list is fetched again
(`game/levels/ServerList.*`, `game/states/ServerScreen.*`). Setting up a server: `server/SELF_HOSTING.md`.
- **All platforms** go through the same HTTP layer, so any base URL works. A failed request whose reason mentions a certificate or TLS is
  reported as such (expired / wrong address / not trusted / could not set up a secure connection) instead of "offline".
- **Windows**: WinHTTP error numbers are mapped (12037 expired, 12038 wrong name, 12045 not trusted, 12157 / 12175 secure failure).
- **Android**: system certificates; a self-signed certificate is refused ("not trusted"). Plain `http://` is blocked by Android 9+.
- **Wii U / 3DS**: the console's TLS stack; a server needs a certificate the console trusts (Let's Encrypt works: the ISRG roots are built in;
  use an RSA certificate for the Wii U). No keyboard in the game there: pick from the list, or add a `servers.json` next to `config.json`.
- Plain `http://` works on Windows, 3DS and Wii U (a server on the home network); the screen warns that it is not encrypted.
