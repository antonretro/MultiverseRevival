#pragma once
#include <string>
#include <utility>
#include <vector>

namespace mvr::net {

struct HttpResponse {
    int status = 0;     // 0 = no answer at all (offline, DNS failure, timeout, or no HTTP support in this build)
    std::string body;   // at most kMaxBody bytes
    std::string error;  // why status is 0
    bool ok() const { return status >= 200 && status < 300; }
};

constexpr size_t kMaxBody = 8u << 20;

// One blocking HTTP(S) request with hard timeouts (resolve / connect / send / receive each <= timeoutMs). Safe to call from a
// worker thread. Windows uses WinHTTP (so https works with the system certificates). Other platforms have no client yet:
// they return status 0 with an error, which the online tab shows as "server offline".
HttpResponse httpRequest(const std::string& method, const std::string& url, const std::string& body,
                         const std::vector<std::pair<std::string, std::string>>& headers, int timeoutMs = 5000);

}  // namespace mvr::net
