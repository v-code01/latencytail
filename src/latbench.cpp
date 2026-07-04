// latbench: closed-loop latency load generator for a llama.cpp server. Holds exactly
// --concurrency requests in flight at all times (C worker threads, each pulling the next job
// until the pool is drained), so every measured request sees a steady in-flight concurrency of
// C. For each request it records time-to-first-token, end-to-end wall time, token count, and
// the full vector of inter-token gaps. One concurrency level per invocation; the reproduce
// script sweeps C. Warmup requests are marked and dropped in analysis. Output is JSONL on
// stdout, one row per request. True OS-thread concurrency (no interpreter lock) so the client
// does not manufacture server-side latency.
#include "httpstream.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace {

// A small pool of similar-length prompts; each request appends its index so decode content
// varies and no two requests are identical, without relying on server-side caching (disabled).
const char* kPrompts[] = {
    "Write a detailed paragraph about the history of the number",
    "Explain in several sentences how a machine could count to",
    "Describe a long journey undertaken by a traveler numbered",
    "Compose a thorough explanation of the concept labeled item",
    "Tell a multi-sentence story about a character known as unit",
};
constexpr int kNumPrompts = 5;

std::string build_body(int req_idx, int n_predict) {
    const char* base = kPrompts[req_idx % kNumPrompts];
    // JSON-escaped by construction (all inputs are plain ASCII words + an integer).
    std::string prompt = std::string(base) + " " + std::to_string(1000 + req_idx) + ":";
    std::string body = "{\"prompt\":\"" + prompt + "\",\"n_predict\":" + std::to_string(n_predict) +
                       ",\"temperature\":0,\"stream\":true,\"cache_prompt\":false}";
    return body;
}

struct Row {
    int req_idx;
    bool warmup;
    lat::RequestResult r;
};

std::string arg_value(int argc, char** argv, const char* key, const std::string& dflt) {
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], key) == 0) {
            return std::string(argv[i + 1]);
        }
    }
    return dflt;
}

void emit(const Row& row, int concurrency, const std::string& model, const std::string& run) {
    const lat::RequestResult& r = row.r;
    const double ttft = static_cast<double>(r.t_first_ns - r.t_send_ns) / 1e6;
    const double e2e = static_cast<double>(r.t_last_ns - r.t_send_ns) / 1e6;
    std::printf("{\"model\":\"%s\",\"run\":\"%s\",\"c\":%d,\"req\":%d,\"warmup\":%s,\"ok\":%s,"
                "\"ttft_ms\":%.4f,\"e2e_ms\":%.4f,\"n_tokens\":%d,\"gaps_ms\":[",
                model.c_str(), run.c_str(), concurrency, row.req_idx, row.warmup ? "true" : "false",
                r.ok ? "true" : "false", ttft, e2e, r.n_tokens);
    for (std::size_t i = 0; i < r.gaps_ms.size(); ++i) {
        std::printf("%s%.4f", i ? "," : "", r.gaps_ms[i]);
    }
    std::printf("]}\n");
}

}  // namespace

int main(int argc, char** argv) {
    const std::string url = arg_value(argc, argv, "--url", "http://127.0.0.1:8081/completion");
    const int concurrency = std::atoi(arg_value(argc, argv, "--concurrency", "1").c_str());
    const int requests = std::atoi(arg_value(argc, argv, "--requests", "40").c_str());
    const int n_predict = std::atoi(arg_value(argc, argv, "--npredict", "64").c_str());
    const int warmup = std::atoi(arg_value(argc, argv, "--warmup", "8").c_str());
    const std::string model = arg_value(argc, argv, "--model", "unknown");
    const std::string run = arg_value(argc, argv, "--run", "0");
    if (concurrency < 1 || requests < 1) {
        std::fprintf(stderr, "concurrency and requests must be >= 1\n");
        return 2;
    }

    curl_global_init(CURL_GLOBAL_ALL);
    std::vector<Row> rows(static_cast<std::size_t>(requests));
    std::atomic<int> next{0};

    auto worker = [&]() {
        for (;;) {
            const int idx = next.fetch_add(1);
            if (idx >= requests) {
                return;
            }
            Row row;
            row.req_idx = idx;
            row.warmup = idx < warmup;
            row.r = lat::stream_completion(url, build_body(idx, n_predict));
            rows[static_cast<std::size_t>(idx)] = std::move(row);
        }
    };

    std::vector<std::thread> pool;
    pool.reserve(static_cast<std::size_t>(concurrency));
    for (int i = 0; i < concurrency; ++i) {
        pool.emplace_back(worker);
    }
    for (std::thread& t : pool) {
        t.join();
    }

    for (const Row& row : rows) {
        emit(row, concurrency, model, run);
    }
    curl_global_cleanup();
    return 0;
}
