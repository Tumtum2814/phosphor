#pragma once
#include <cstddef>
#include <cstdint>

namespace provider_http {
constexpr uint64_t BODY_TIMEOUT_MS = 15000;
enum class Error { None, Timeout, Cancelled, Truncated, Malformed, Overflow };
enum class Framing { Length, Chunked, Close };
struct Source {
 virtual ~Source() = default;
 virtual uint64_t nowMs() = 0;
 virtual bool permitted() = 0;
 virtual int available() = 0;
 // Must be a nonblocking read of at most available() bytes.
 virtual int read(uint8_t* bytes, size_t count) = 0;
 virtual bool connected() = 0;
 virtual void waitOneMs() = 0;
};
struct Result { Error error; size_t size; };
// Headers are already parsed by HTTPClient. Reject ambiguous/unsupported framing.
bool framing(const char* transferEncoding, const char* contentLength,
             Framing& mode, uint64_t& length);
// Caller owns the fixed output buffer; capacity excludes its trailing NUL byte.
// No allocations. Chunk size/extensions/trailer lines are capped at 1024 bytes,
// with a shared 16 KiB metadata budget. Partial output is never a successful body.
// startedMs is a uint64_t monotonic timestamp (not wall clock or 32-bit millis).
Result readBody(Source&, Framing, uint64_t length, char* output, size_t capacity,
                uint64_t startedMs);
}
