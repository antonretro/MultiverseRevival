#include "engine/net/HttpWire.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace mvr::net {

ParsedUrl parseUrl(const std::string& url) {
    ParsedUrl u;
    size_t at = 0;
    if (url.compare(0, 8, "https://") == 0) { u.https = true; u.port = 443; at = 8; }
    else if (url.compare(0, 7, "http://") == 0) { at = 7; }
    else return u;
    const size_t slash = url.find_first_of("/?#", at);
    std::string hostPort = url.substr(at, slash == std::string::npos ? std::string::npos : slash - at);
    u.path = slash == std::string::npos ? "/" : url.substr(slash);
    if (u.path[0] != '/') u.path = "/" + u.path;
    const size_t hash = u.path.find('#');
    if (hash != std::string::npos) u.path.resize(hash);
    const size_t colon = hostPort.rfind(':');
    if (colon != std::string::npos && hostPort.find(']') == std::string::npos) {
        const std::string p = hostPort.substr(colon + 1);
        if (p.empty() || p.size() > 5 || !std::all_of(p.begin(), p.end(), [](unsigned char c) { return std::isdigit(c); })) return u;
        u.port = std::atoi(p.c_str());
        hostPort.resize(colon);
    }
    if (hostPort.empty() || u.port <= 0 || u.port > 65535) return u;
    for (unsigned char c : hostPort)
        if (c <= ' ' || c == '\\' || c == '@') return u;  // no credentials, no whitespace, no header injection
    u.host = hostPort;
    u.ok = true;
    return u;
}

std::string buildRequest(const std::string& method, const ParsedUrl& u, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers) {
    std::string r = method + " " + u.path + " HTTP/1.1\r\n";
    r += "Host: " + u.host + ((u.https ? u.port != 443 : u.port != 80) ? ":" + std::to_string(u.port) : "") + "\r\n";
    r += "User-Agent: MultiverseRevival/1.0\r\nAccept: */*\r\nConnection: close\r\n";
    for (const auto& h : headers) {
        // Header names and values never contain line breaks (injection guard); skip a header that does.
        if (h.first.find_first_of("\r\n:") != std::string::npos || h.second.find_first_of("\r\n") != std::string::npos) continue;
        std::string lower = h.first;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower == "host" || lower == "content-length" || lower == "connection") continue;
        r += h.first + ": " + h.second + "\r\n";
    }
    if (!body.empty() || method == "POST" || method == "PUT") r += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    r += "\r\n";
    r += body;
    return r;
}

namespace {
std::string lowerOf(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}
}  // namespace

bool ResponseParser::parseHead() {
    const size_t end = buf_.find("\r\n\r\n");
    if (end == std::string::npos) {
        if (buf_.size() > 64 * 1024) { error_ = "reply header too big"; return false; }
        return true;  // need more
    }
    const std::string head = buf_.substr(0, end);
    buf_.erase(0, end + 4);
    size_t eol = head.find("\r\n");
    const std::string line = head.substr(0, eol);
    if (line.compare(0, 5, "HTTP/") != 0 || line.size() < 12) { error_ = "not an HTTP reply"; return false; }
    const size_t sp = line.find(' ');
    status_ = sp == std::string::npos ? 0 : std::atoi(line.c_str() + sp + 1);
    if (status_ < 100 || status_ > 599) { error_ = "bad HTTP status"; return false; }
    while (eol != std::string::npos) {
        const size_t next = head.find("\r\n", eol + 2);
        const std::string h = head.substr(eol + 2, next == std::string::npos ? std::string::npos : next - eol - 2);
        eol = next;
        const size_t colon = h.find(':');
        if (colon == std::string::npos) continue;
        const std::string name = lowerOf(h.substr(0, colon));
        std::string val = h.substr(colon + 1);
        val.erase(0, val.find_first_not_of(" \t"));
        if (name == "content-length") {
            char* endp = nullptr;
            const unsigned long long n = std::strtoull(val.c_str(), &endp, 10);
            if (endp == val.c_str() || n > kMaxBody) { error_ = "reply too big"; return false; }
            hasLength_ = true;
            length_ = static_cast<size_t>(n);
        } else if (name == "transfer-encoding" && lowerOf(val).find("chunked") != std::string::npos) {
            chunked_ = true;
        }
    }
    haveHead_ = true;
    if (status_ == 204 || status_ == 304 || (status_ >= 100 && status_ < 200) || (hasLength_ && length_ == 0 && !chunked_)) complete_ = true;
    return true;
}

bool ResponseParser::pump() {
    if (!haveHead_ && !complete_) {
        if (!parseHead()) return false;
        if (!haveHead_) return true;
    }
    if (complete_) return true;
    if (chunked_) {
        for (;;) {
            if (chunkState_ == Chunk::Size) {
                const size_t eol = buf_.find("\r\n");
                if (eol == std::string::npos) return buf_.size() < 1024 || (error_ = "bad chunk", false);
                char* endp = nullptr;
                const unsigned long n = std::strtoul(buf_.c_str(), &endp, 16);
                if (endp == buf_.c_str()) { error_ = "bad chunk size"; return false; }
                buf_.erase(0, eol + 2);
                if (n == 0) { chunkState_ = Chunk::Trailer; continue; }
                if (body_.size() + n > kMaxBody) { error_ = "reply too big"; return false; }
                chunkLeft_ = n;
                chunkState_ = Chunk::Data;
            } else if (chunkState_ == Chunk::Data) {
                const size_t take = std::min(chunkLeft_, buf_.size());
                body_.append(buf_, 0, take);
                buf_.erase(0, take);
                chunkLeft_ -= take;
                if (chunkLeft_ > 0) return true;
                chunkState_ = Chunk::DataEnd;
            } else if (chunkState_ == Chunk::DataEnd) {
                if (buf_.size() < 2) return true;
                if (buf_.compare(0, 2, "\r\n") != 0) { error_ = "bad chunk end"; return false; }
                buf_.erase(0, 2);
                chunkState_ = Chunk::Size;
            } else {  // trailers: skip until the blank line
                const size_t eol = buf_.find("\r\n");
                if (eol == std::string::npos) return true;
                const bool blank = eol == 0;
                buf_.erase(0, eol + 2);
                if (blank) { complete_ = true; return true; }
            }
        }
    }
    if (hasLength_) {
        const size_t need = length_ - body_.size();
        const size_t take = std::min(need, buf_.size());
        body_.append(buf_, 0, take);
        buf_.erase(0, take);
        if (body_.size() == length_) complete_ = true;
        return true;
    }
    // No length, not chunked: the body runs until the server closes the connection.
    if (body_.size() + buf_.size() > kMaxBody) { error_ = "reply too big"; return false; }
    body_ += buf_;
    buf_.clear();
    return true;
}

bool ResponseParser::feed(const char* data, size_t n) {
    if (failed_) return false;
    if (complete_) return true;
    buf_.append(data, n);
    if (!pump()) { failed_ = true; return false; }
    return true;
}

bool ResponseParser::finish() {
    if (failed_) return false;
    if (complete_) return true;
    if (haveHead_ && !hasLength_ && !chunked_) { complete_ = true; return true; }  // close-delimited
    if (error_.empty()) error_ = haveHead_ ? "the connection closed before the reply was complete" : "no reply";
    return false;
}

HttpResponse requestOverTransport(Transport& t, const std::string& method, const std::string& url, const std::string& body,
                                  const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs) {
    HttpResponse res;
    const ParsedUrl u = parseUrl(url);
    if (!u.ok) { res.error = "bad URL"; return res; }
    if (body.size() > kMaxBody) { res.error = "request too big"; return res; }
    std::string err;
    if (!t.connect(u.host, u.port, u.https, timeoutMs, err)) { res.error = err.empty() ? "cannot connect" : err; return res; }
    const std::string req = buildRequest(method, u, body, headers);
    if (!t.send(req.data(), req.size())) { res.error = "send failed"; return res; }
    ResponseParser p;
    char buf[8192];
    for (;;) {
        const int n = t.recv(buf, sizeof buf);
        if (n < 0) { res.error = "no answer (timeout or connection error)"; return res; }
        if (n == 0) break;
        if (!p.feed(buf, static_cast<size_t>(n))) { res.error = p.error(); return res; }
        if (p.complete()) break;
    }
    if (!p.finish()) { res.error = p.error(); return res; }
    res.status = p.status();
    res.body = p.body();
    return res;
}

}  // namespace mvr::net
