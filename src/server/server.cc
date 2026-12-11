#include <sourcemeta/core/error.h>
#include <sourcemeta/core/numeric.h>
#include <sourcemeta/core/preprocessor.h>
#include <sourcemeta/core/stacktrace.h>
#include <sourcemeta/core/uritemplate.h>
#include <sourcemeta/one/actions.h>

#include <unistd.h> // write, STDERR_FILENO

#include <array>       // std::array
#include <atomic>      // std::atomic
#include <chrono>      // std::chrono::steady_clock, std::chrono::milliseconds
#include <csignal>     // std::signal, SIGINT, SIGTERM
#include <cstddef>     // std::size_t
#include <cstdio>      // std::setvbuf, stderr, _IOLBF
#include <cstdlib>     // EXIT_FAILURE, EXIT_SUCCESS
#include <filesystem>  // std::filesystem
#include <iostream>    // std::cerr
#include <limits>      // std::numeric_limits
#include <optional>    // std::optional
#include <print>       // std::println
#include <string>      // std::string, std::to_string
#include <string_view> // std::string_view
#include <thread>      // std::this_thread

// POSIX.1-2017 §2.4.3 limits signal handlers to a fixed function set,
// and C++ only allows `std::atomic<T>::store` from one when the type
// is lock-free. The vast majority of targets we care about make
// `std::atomic<bool>` lock-free, but assert it at compile time so
// porting to anything exotic fails loud instead of silently.
static_assert(std::atomic<bool>::is_always_lock_free,
              "The signal handler below stores into std::atomic<bool>, "
              "which must be lock-free for the store to be "
              "async-signal-safe on this target");

// Whether a signal asking this process to go away has arrived. A server is a
// library and may be one of several, so which signals end a process is for a
// `main` to decide and not for one of them to take over
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
static std::atomic<bool> termination_requested{false};

// POSIX.1-2017 §2.4.3: limited to the async-signal-safe set.
// `write(2)` is on it, and an atomic store on a lock-free type is
// safe in practice. No formatting, no allocation, no locks.
static auto on_signal(int /* signal */) noexcept -> void {
  constexpr std::string_view MESSAGE{"Terminating on requested signal\n"};
  [[maybe_unused]] const auto written{
      ::write(STDERR_FILENO, MESSAGE.data(), MESSAGE.size())};
  termination_requested.store(true, std::memory_order_release);
}

// TODO: Maybe we should merge this entire function into `Router`?
static auto dispatch(sourcemeta::one::Router &actions,
                     const sourcemeta::core::URITemplateRouterView &router,
                     sourcemeta::one::HTTPRequest &request,
                     sourcemeta::one::HTTPResponse &response) noexcept -> void {
  try {
    request.negotiate();
    if (request.satisfiable_encoding()) {
      thread_local std::array<
          std::string_view,
          std::numeric_limits<
              sourcemeta::core::URITemplateRouter::Index>::max()>
          matches;
      std::size_t matches_size{0};
      const auto match_result{
          router.match(request.path(), [&matches_size](const auto index, auto,
                                                       const auto value) {
            matches[index] = value;
            matches_size = static_cast<std::size_t>(index) + 1;
          })};

      actions.dispatch(match_result.first, match_result.second,
                       std::span{matches.data(), matches_size}, request,
                       response);
    } else {
      actions.error(
          request, response, sourcemeta::core::HTTP_STATUS_NOT_ACCEPTABLE,
          "urn:sourcemeta:one:cannot-satisfy-content-encoding",
          "The server cannot satisfy the request content encoding", "*");
    }
  } catch (const std::exception &error) {
    actions.error(request, response,
                  sourcemeta::core::HTTP_STATUS_INTERNAL_SERVER_ERROR,
                  "urn:sourcemeta:one:uncaught-error", error.what(), "*");
  } catch (...) {
    actions.error(request, response,
                  sourcemeta::core::HTTP_STATUS_INTERNAL_SERVER_ERROR,
                  "urn:sourcemeta:one:uncaught-error",
                  "An unknown unexpected error occurred", "*");
  }
}

SOURCEMETA_FORCEINLINE inline auto print_usage(const std::string_view program)
    -> void {
  std::println(stderr, "Usage: {} <path/to/output/directory> <port>", program);
}

// We try to keep this function as straight to the point as possible
// with minimal input validation (outside debug builds). The intention
// is for the server to start running and bind to the port as quickly
// as possible, so we can take better advantage of scale-to-zero.
auto main(int argc, char *argv[]) noexcept -> int {
  const auto timestamp_start{std::chrono::steady_clock::now()};
  sourcemeta::core::stacktrace_on_crash();

  // Default stderr is unbuffered, so every `std::print` fragment turns
  // into its own `write` syscall. Line-buffer it so each request log
  // line lands on stderr as one syscall instead of several.
  [[maybe_unused]] const auto buffered{
      std::setvbuf(stderr, nullptr, _IOLBF, 0)};

  try {
    const auto program{std::filesystem::path{argv[0]}.filename().string()};

    std::println(stderr, "Sourcemeta One {} v{}", sourcemeta::one::edition(),
                 sourcemeta::one::version());

    if (argc != 3) [[unlikely]] {
      print_usage(program);
      return EXIT_FAILURE;
    }

    const std::string_view port_argument{argv[2]};
    const auto parsed_port{sourcemeta::core::to_uint16_t(port_argument)};
    if (!parsed_port.has_value() || parsed_port.value() == 0) [[unlikely]] {
      print_usage(program);
      std::println(stderr, "error: The port must be a valid TCP port");
      return EXIT_FAILURE;
    }

    const auto port{parsed_port.value()};

    // Note we purposely DO NOT canonicalise in order to NOT resolve
    // symlinks in the output location
    const std::filesystem::path base{argv[1]};
    if (!base.is_absolute()) [[unlikely]] {
      print_usage(program);
      std::println(stderr, "error: The output directory path must be absolute");
      return EXIT_FAILURE;
    }

    const sourcemeta::core::URITemplateRouterView router{base / "routes.bin"};
    sourcemeta::one::Router actions{base, router,
                                    sourcemeta::one::CONSTRUCTORS};

    // Owned before anything can be accepted. A caller that waits for the
    // readiness line and then asks this process to go away would otherwise be
    // able to land in the window before these are installed, where the default
    // disposition kills it outright rather than letting it stop gracefully
    [[maybe_unused]] const auto previous_interrupt{
        std::signal(SIGINT, on_signal)};
    [[maybe_unused]] const auto previous_termination{
        std::signal(SIGTERM, on_signal)};

    std::optional<sourcemeta::one::HTTPServer> server;
    try {
      server.emplace(
          port, 0,
          [&actions, &router](sourcemeta::one::HTTPRequest &request,
                              sourcemeta::one::HTTPResponse &response) {
            dispatch(actions, router, request, response);
          });
    } catch (const sourcemeta::one::HTTPServerListenError &error) {
      sourcemeta::one::http_log("Failed to listen on port " +
                                std::to_string(error.port()));
      sourcemeta::one::http_log("The server could not start");
      return EXIT_FAILURE;
    } catch (const sourcemeta::core::Error &error) {
      sourcemeta::one::http_log(error.what());
      sourcemeta::one::http_log("The server could not start");
      return EXIT_FAILURE;
    }

    const auto duration{std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - timestamp_start)};
    sourcemeta::one::http_log("Listening on port " +
                              std::to_string(server->port()) + " in " +
                              std::to_string(duration.count()) + " ms");

    // Poll on this thread so there is no separate watcher thread to
    // schedule. Exits when a signal arrived or every worker has
    // already gone on its own. The predicate is checked before
    // each sleep so the failure path does not pay a poll tick.
    while (!termination_requested.load(std::memory_order_acquire) &&
           server->running()) {
      std::this_thread::sleep_for(std::chrono::milliseconds{50});
    }

    if (termination_requested.load(std::memory_order_acquire)) {
      server->stop();
      sourcemeta::one::http_log("The server stopped gracefully");
      return EXIT_SUCCESS;
    }

    sourcemeta::one::http_log("Every worker stopped on its own");
    return EXIT_FAILURE;
  } catch (const std::exception &error) {
    std::cerr << "unexpected error: " << error.what() << "\n";
    return EXIT_FAILURE;
  }
}
