#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "engine/net/Http.h"

namespace mvr::net {

// HTTP/1.1 over any byte stream: the part of a client that does not depend on the platform. Used by the backends that talk to a
// socket themselves (Wii U with its NSSL TLS stack; plain Winsock/BSD sockets for the Windows test of this code). Windows (WinHTTP)
// and Android (HttpURLConnection) use their system client instead. Pure code, so tests can feed it canned bytes.

struct ParsedUrl {
    bool ok = false;
    bool https = false;
    std::string host;
    int port = 80;
    std::string path;  // "/api/health?x=1", never empty
};
ParsedUrl parseUrl(const std::string& url);

// The full request: "METHOD path HTTP/1.1", Host, Connection: close, Content-Length when there is a body, User-Agent, headers.
std::string buildRequest(const std::string& method, const ParsedUrl& u, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers);

// Feeds a response in as it arrives. Understands Content-Length, chunked transfer encoding, and "read until the server closes".
class ResponseParser {
public:
    // Returns false on a malformed response or one that grows past kMaxBody; then error() says why.
    bool feed(const char* data, size_t n);
    // Call when the connection closed. True when the response is complete (also a close-delimited body).
    bool finish();
    bool complete() const { return complete_; }
    int status() const { return status_; }
    const std::string& body() const { return body_; }
    const std::string& error() const { return error_; }

private:
    bool parseHead();
    bool pump();
    std::string buf_, body_, error_;
    int status_ = 0;
    bool haveHead_ = false, chunked_ = false, hasLength_ = false, complete_ = false, failed_ = false;
    size_t length_ = 0;
    size_t chunkLeft_ = 0;
    enum class Chunk { Size, Data, DataEnd, Trailer } chunkState_ = Chunk::Size;
};

// A connected byte stream. send() writes everything or fails; recv() blocks up to its own timeout and returns bytes read, 0 on a
// clean close, -1 on error or timeout.
class Transport {
public:
    virtual ~Transport() = default;
    virtual bool connect(const std::string& host, int port, bool tls, int timeoutMs, std::string& error) = 0;
    virtual bool send(const char* data, size_t n) = 0;
    virtual int recv(char* buf, size_t cap) = 0;
};

// One request over `t`. Never blocks longer than about `timeoutMs` per step; always fills in `error` when status is 0.
HttpResponse requestOverTransport(Transport& t, const std::string& method, const std::string& url, const std::string& body,
                                  const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs);

// Plain-HTTP sockets (Winsock / BSD): the Transport the tests use on Windows. https is refused. Defined in HttpSockets.cpp.
HttpResponse httpRequestSockets(const std::string& method, const std::string& url, const std::string& body,
                                const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs = 5000);

}  // namespace mvr::net
