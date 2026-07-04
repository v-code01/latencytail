// Streaming HTTP client for llama.cpp /completion, built on libcurl. One blocking call per
// request; the caller runs many on separate threads to get TRUE concurrency (no interpreter
// lock), which is the point - a client that serializes token handling would manufacture the
// very latency we are trying to measure on the server. Each SSE "data:" line is timestamped on
// arrival with a monotonic raw clock, yielding time-to-first-token, inter-token gaps, and the
// end-to-end wall time for one request.
#pragma once
#include <curl/curl.h>
#include <time.h>

#include <cstdint>
#include <string>
#include <vector>

namespace lat {

// Monotonic, not subject to NTP steps. CLOCK_MONOTONIC_RAW where available (macOS/Linux).
inline std::int64_t now_ns() {
    struct timespec ts;
#if defined(CLOCK_MONOTONIC_RAW)
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);
#else
    clock_gettime(CLOCK_MONOTONIC, &ts);
#endif
    return static_cast<std::int64_t>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
}

struct RequestResult {
    bool ok = false;
    std::int64_t t_send_ns = 0;   // just before the request goes out
    std::int64_t t_first_ns = 0;  // arrival of the first token event (TTFT = first - send)
    std::int64_t t_last_ns = 0;   // arrival of the final token event
    int n_tokens = 0;             // number of token events seen
    std::vector<double> gaps_ms;  // inter-token gaps, one per adjacent pair
};

namespace detail {

struct StreamState {
    RequestResult* out;
    std::string buf;          // accumulates partial SSE lines across recv callbacks
    std::int64_t prev_ns = 0;
};

// libcurl write callback: fires as bytes arrive. Split on newlines; every complete line that
// begins with "data:" is one token event, timestamped now. Partial trailing line is retained.
inline std::size_t on_data(char* ptr, std::size_t size, std::size_t nmemb, void* userp) {
    const std::size_t n = size * nmemb;
    auto* st = static_cast<StreamState*>(userp);
    st->buf.append(ptr, n);
    std::size_t nl;
    while ((nl = st->buf.find('\n')) != std::string::npos) {
        const std::string line = st->buf.substr(0, nl);
        st->buf.erase(0, nl + 1);
        if (line.rfind("data:", 0) != 0) {
            continue;  // skip SSE keep-alives / blank separators
        }
        const std::int64_t t = now_ns();
        RequestResult* r = st->out;
        if (r->n_tokens == 0) {
            r->t_first_ns = t;
        } else {
            r->gaps_ms.push_back(static_cast<double>(t - st->prev_ns) / 1e6);
        }
        st->prev_ns = t;
        r->t_last_ns = t;
        r->n_tokens += 1;
    }
    return n;
}

}  // namespace detail

// Issue one streaming POST of `body` (a JSON string with "stream":true) to `url`. Blocking.
inline RequestResult stream_completion(const std::string& url, const std::string& body) {
    RequestResult res;
    CURL* h = curl_easy_init();
    if (h == nullptr) {
        return res;
    }
    detail::StreamState st{&res, {}, 0};
    struct curl_slist* hdr = curl_slist_append(nullptr, "Content-Type: application/json");
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, hdr);
    curl_easy_setopt(h, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, detail::on_data);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &st);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 120L);
    res.t_send_ns = now_ns();
    const CURLcode rc = curl_easy_perform(h);
    res.ok = (rc == CURLE_OK) && res.n_tokens > 0;
    curl_slist_free_all(hdr);
    curl_easy_cleanup(h);
    return res;
}

}  // namespace lat
