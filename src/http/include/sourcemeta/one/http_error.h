#ifndef SOURCEMETA_ONE_HTTP_ERROR_H
#define SOURCEMETA_ONE_HTTP_ERROR_H

#include <sourcemeta/core/error.h>

#include <cstdint> // std::uint16_t

namespace sourcemeta::one {

// Nothing could be bound on the port a server was asked for, which is what a
// port already held by something unwilling to share it leaves behind. The
// port reads as 0 when a server asked for any free one and not even that
// could be bound
class HTTPServerListenError : public sourcemeta::core::Error {
public:
  HTTPServerListenError(const sourcemeta::core::StaticString message,
                        const std::uint16_t port)
      : sourcemeta::core::Error{message}, port_{port} {
  }

  // The port that could not be bound
  [[nodiscard]] auto port() const noexcept -> std::uint16_t {
    return this->port_;
  }

private:
  std::uint16_t port_;
};

} // namespace sourcemeta::one

#endif
