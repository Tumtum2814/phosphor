#pragma once
#include "ProviderHttpBody.h"
#include "ProviderModels.h"
namespace provider_http {
// Only a fresh, CA/hostname-verified TLS connection may be passed here.
// No predrain, redirects, reuse, String parsing or dynamic protocol buffers.
struct ExchangeSource : Source {
 virtual size_t write(const uint8_t*, size_t) = 0;
};
struct ExchangeResult {
 Error error=Error::None;
 int status=0;
 unsigned retryAfter=0;
 size_t size=0;
};
bool validRequest(const providers::Request&);
// One shared 15s monotonic budget for request writes, headers, and body.
// Check cancellation before the first command byte and around every I/O call.
ExchangeResult exchange(ExchangeSource&, const providers::Request&, char* output,
                        size_t capacity, uint64_t startedMs);
}
