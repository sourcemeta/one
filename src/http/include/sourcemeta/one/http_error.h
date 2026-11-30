#ifndef SOURCEMETA_ONE_HTTP_ERROR_H
#define SOURCEMETA_ONE_HTTP_ERROR_H

#include <sourcemeta/core/error.h>

#include <cstdint> // std::uint16_t

namespace sourcemeta::one {

// Nothing could be bound on the port a server was asked for, which is what a
// port already held by something unwilling to share it leaves behind
class HTTPServerListenError : public sourcemeta::core::Error {
public:
  HTTPServerListenError(const sourcemeta::core::StaticString message,
                        const std::uint16_t port)
      : sourcemeta::core::Error{message}, port_{port} {}

  // The port that could not be bound
  [[nodiscard]] auto port() const noexcept -> std::uint16_t {
    return this->port_;
  }

private:
  std::uint16_t port_;
};

// A server was asked for any free port and for more than one worker at once.
// Workers share a port through SO_REUSEPORT, which is only set for a port
// somebody named, so each would be handed a different one and there would be
// no single port to report
class HTTPServerConcurrencyError : public sourcemeta::core::Error {
public:
  HTTPServerConcurrencyError(const sourcemeta::core::StaticString message,
                             const unsigned int concurrency)
      : sourcemeta::core::Error{message}, concurrency_{concurrency} {}

  // The number of workers that was asked for
  [[nodiscard]] auto concurrency() const noexcept -> unsigned int {
    return this->concurrency_;
  }

private:
  unsigned int concurrency_;
};

} // namespace sourcemeta::one

#endif
