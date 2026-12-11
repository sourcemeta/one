#ifndef SOURCEMETA_ONE_HTTP_SERVER_H
#define SOURCEMETA_ONE_HTTP_SERVER_H

#include <sourcemeta/one/http_error.h>
#include <sourcemeta/one/http_request.h>
#include <sourcemeta/one/http_response.h>
#include <sourcemeta/one/http_uwebsockets.h>

#include <algorithm> // std::max
#include <atomic>    // std::atomic
#include <cassert>   // assert
#include <chrono>    // std::chrono::milliseconds
#include <cstddef>   // std::ptrdiff_t
#include <cstdint>   // std::uint16_t
#include <exception> // std::exception_ptr, std::current_exception, std::rethrow_exception
#include <functional> // std::function
#include <latch>      // std::latch
#include <memory>     // std::unique_ptr, std::make_unique
#include <mutex>      // std::mutex, std::scoped_lock
#include <thread>     // std::thread, std::thread::hardware_concurrency
#include <utility>    // std::move
#include <vector>     // std::vector

// Closing a bare descriptor is the socket library's own business, as only it
// knows what one is on the platform at hand, but it keeps that out of its
// public surface
extern "C" void bsd_close_socket(LIBUS_SOCKET_DESCRIPTOR descriptor);

namespace sourcemeta::one {

class HTTPServer {
public:
  // Every worker calls the same handler at the same time, so whoever hands one
  // over owes it that calling it concurrently is safe. Nothing here can hold
  // them to that, since calling a `std::function` does not reach through to
  // whatever it wraps, and a handler that keeps state of its own would have
  // every worker changing it at once. Erasing the type rather than templating
  // the server on it is what lets one be held, passed, and stood up beside
  // another
  using RequestHandler = std::function<void(HTTPRequest &, HTTPResponse &)>;

  // Comes up and returns once it is listening, which is what lets whoever
  // stood it up do anything else at all afterwards. A port of 0 asks for any
  // free one, which `port` then reports. A concurrency of 0 asks for a worker
  // per hardware thread. Throws if nothing could be bound
  HTTPServer(const std::uint16_t port, const unsigned int concurrency,
             RequestHandler on_request)
      : concurrency_{concurrency == 0
                         ? std::max(1U, std::thread::hardware_concurrency())
                         : concurrency},
        on_request_{std::move(on_request)},
        setup_barrier_{static_cast<std::ptrdiff_t>(this->concurrency_ + 1)},
        teardown_barrier_{static_cast<std::ptrdiff_t>(this->concurrency_)},
        // std::atomic is neither copyable nor movable, so std::vector
        // operations on it are awkward. A heap-allocated array sized
        // once at construction is the cleanest owning shape.
        // NOLINTNEXTLINE(modernize-avoid-c-arrays)
        apps_{std::make_unique<std::atomic<uWS::SSLApp *>[]>(
            this->concurrency_)} {
    // A port the kernel chooses cannot be shared, since uSockets only sets
    // SO_REUSEPORT for a port somebody named. Settling on one up front is
    // what lets more than one worker answer on the same port, and what lets
    // `port` have a single answer to report
    const auto target_port{(port == 0 && this->concurrency_ > 1)
                               ? HTTPServer::any_free_port()
                               : port};

    for (unsigned int index{0}; index < this->concurrency_; ++index) {
      this->apps_[index].store(nullptr, std::memory_order_relaxed);
    }

    this->workers_alive_.store(this->concurrency_, std::memory_order_relaxed);
    this->threads_.reserve(this->concurrency_);

    unsigned int started{0};
    try {
      while (started < this->concurrency_) {
        this->threads_.emplace_back(std::make_unique<std::thread>(
            [this, index = started, target_port] -> void {
              this->work(index, target_port);
            }));
        ++started;
      }
    } catch (...) {
      // A worker nobody could start will never arrive on the barrier, and the
      // workers already waiting on it would wait forever. Arriving on behalf
      // of the ones that do not exist is what lets the rest through to where
      // they can be stopped, so a server that could not be built leaves
      // nothing of itself behind either
      for (unsigned int index{started}; index < this->concurrency_; ++index) {
        this->workers_alive_.fetch_sub(1, std::memory_order_release);
        this->setup_barrier_.count_down();
        this->teardown_barrier_.count_down();
      }

      this->setup_barrier_.arrive_and_wait();
      this->stop();
      throw;
    }

    // Wait until every worker has listened and published its app pointer.
    // Without this gate a stop could run its close sweep while some `apps_`
    // slots are still nullptr, leaving the corresponding `app->run()` loops
    // without a deferred close and the join below hanging forever
    this->setup_barrier_.arrive_and_wait();

    if (this->setup_failures_.load(std::memory_order_acquire) > 0) {
      this->stop();
      throw HTTPServerListenError{"Could not listen on the given port",
                                  target_port};
    }
  }

  ~HTTPServer() {
    this->stop();
  }

  HTTPServer(const HTTPServer &) = delete;
  HTTPServer(HTTPServer &&) = delete;
  auto operator=(const HTTPServer &) -> HTTPServer & = delete;
  auto operator=(HTTPServer &&) -> HTTPServer & = delete;

  // The port actually bound, which is the one that was asked for unless any
  // free one was
  [[nodiscard]] auto port() const noexcept -> std::uint16_t {
    return this->port_.load(std::memory_order_acquire);
  }

  // Whether any worker is still serving. False once a stop has swept them, and
  // also once they have all gone on their own
  [[nodiscard]] auto running() const noexcept -> bool {
    return this->workers_alive_.load(std::memory_order_acquire) > 0;
  }

  // Stops accepting, closes every listen socket, and returns once every worker
  // has gone. Saying it more than once says nothing the second time. Said from
  // whichever thread stood the server up, never from a handler, since a worker
  // cannot wait for itself to finish.
  //
  // Reports nothing back, and is `noexcept` on purpose even though taking the
  // lock, handing a close to a loop, and joining can each throw. There is no
  // answer to a close that could not be delivered other than going down
  // loudly, since the alternative is a process carrying a loop that nothing
  // can stop any more. The destructor says this too, so it could not throw
  // its way out either way
  auto stop() noexcept -> void {
    if (this->stopped_) {
      return;
    }

    this->stopped_ = true;
    this->should_stop_.store(true, std::memory_order_release);
    // Give any preOpen call already in flight time to finish against the old
    // listen sockets before they disappear
    std::this_thread::sleep_for(std::chrono::milliseconds{50});

    // A worker whose `listen` failed returns from `run` straight away and
    // tears its own app down, so reading a pointer here and then deferring
    // onto it has to exclude that, or the close lands on a freed app
    {
      const std::scoped_lock guard{this->teardown_mutex_};
      for (unsigned int index{0}; index < this->concurrency_; ++index) {
        auto *app{this->apps_[index].load(std::memory_order_acquire)};
        if (app != nullptr) {
          // `us_socket_context_close` must run on the loop's thread
          app->getLoop()->defer([app] -> void { app->close(); });
        }
      }
    }

    for (auto &thread : this->threads_) {
      if (thread->joinable()) {
        thread->join();
      }
    }
  }

private:
  // A port nothing else is holding, asked of the kernel and given straight
  // back. Nothing holds it in between, so another server can name it first.
  // One that asks for a port of its own makes the listen below fail, while one
  // that asks to share, as this server does, binds alongside the workers and
  // the kernel splits connections between the two. Naming a port is what
  // invites that sharing, so it is true of any named port and not only of a
  // resolved one
  // Binds any free port and hands it straight back, answering which it was,
  // or 0 if it could not say. Belongs on a thread of its own, which is what
  // `any_free_port` is for
  static auto probe_free_port() -> std::uint16_t {
    uWS::SocketContextOptions options{};
    uWS::SSLApp app{options};

    std::uint16_t found{0};
    auto listening{false};
    app.listen(0,
               [&found, &listening](us_listen_socket_t *const socket) -> void {
                 if (socket == nullptr) {
                   return;
                 }

                 // There is a socket to hand back from here on, whatever else
                 // goes wrong below
                 listening = true;

                 // Answers -1 when it cannot say, which is not a port
                 const auto local{us_socket_local_port(
                     true, reinterpret_cast<struct us_socket_t *>(socket))};
                 if (local > 0) {
                   found = static_cast<std::uint16_t>(local);
                 }
               });

    if (!listening) {
      return 0;
    }

    try {
      // The close is deferred and the loop then runs, which is what hands the
      // socket back rather than only the port. uSockets frees a closed socket
      // in its loop's post phase, so closing on a loop that never runs would
      // keep the socket. The loop has nothing left to poll once that socket is
      // gone, so it falls out of `run` on its own
      app.getLoop()->defer([&app] -> void { app.close(); });
      app.run();
    } catch (...) {
      // However that went wrong, the port still has to go back, or it stays
      // bound for as long as this process lives. This leaves the socket for a
      // loop that will not run again, which is the cheaper of the two
      app.close();
      throw;
    }

    return found;
  }

  static auto any_free_port() -> std::uint16_t {
    std::uint16_t found{0};
    std::exception_ptr failure;

    // On a thread of its own, so that the probe has a loop of its own. An app
    // has to be built, closed, and torn down on the thread whose loop ran it,
    // and running the loop of whichever thread asked for this server would
    // mean serving whatever that loop was already carrying. Anything thrown
    // over there is carried back by hand, since an exception left to escape a
    // thread takes the whole process with it
    std::thread probe{[&found, &failure] -> void {
      try {
        found = HTTPServer::probe_free_port();
      } catch (...) {
        failure = std::current_exception();
      }
    }};

    probe.join();

    if (failure) {
      std::rethrow_exception(failure);
    }

    if (found == 0) {
      throw HTTPServerListenError{"Could not find a free port to listen on",
                                  found};
    }

    return found;
  }

  // This server is not going to serve, so it stops accepting right away. That
  // is what keeps `load_balance` from reaching for the app of a worker that is
  // already on its way out, which it reads without the teardown lock so that
  // accepting a connection costs nothing
  auto refuse() noexcept -> void {
    this->setup_failures_.fetch_add(1, std::memory_order_release);
    this->should_stop_.store(true, std::memory_order_release);
  }

  // Builds this worker's app and starts it listening. Answers nullptr when
  // anything could not be set up, which is counted so whoever stood the server
  // up refuses rather than being handed one with a worker missing
  auto build(const std::uint16_t port) noexcept -> uWS::SSLApp * {
    try {
      // uWS provides slow-loris protection out of the box, so
      // we don't have to configure any of it ourselves.
      uWS::SocketContextOptions options{};
      auto app{std::make_unique<uWS::SSLApp>(options)};

      app->any(
          "/*",
          // NOLINTNEXTLINE(bugprone-exception-escape)
          [this](auto *const raw_response,
                 auto *const raw_request) noexcept -> void {
            HTTPResponse response{raw_response};
            HTTPRequest request{raw_request, raw_response};
            try {
              this->on_request_(request, response);
            } catch (...) {
              response.write_status(
                  sourcemeta::core::HTTP_STATUS_INTERNAL_SERVER_ERROR);
              response.send_without_content();
              request.observation().record(
                  sourcemeta::core::HTTP_STATUS_INTERNAL_SERVER_ERROR.code);
            }
          });

      auto listening{false};
      {
        const std::scoped_lock guard{this->setup_mutex_};
        app->listen(
            static_cast<int>(port),
            [this, port, &listening](us_listen_socket_t *const socket) -> void {
              if (socket == nullptr) {
                return;
              }

              // There is a socket for a stop to close from here on, whatever
              // else goes wrong below
              listening = true;

              // Answers -1 when it cannot say, which is not a port, and
              // leaves a server that was asked for any free one with nothing
              // to report
              const auto local{us_socket_local_port(
                  true, reinterpret_cast<struct us_socket_t *>(socket))};
              if (local <= 0) {
                this->refuse();
                return;
              }

              const auto bound_port{static_cast<std::uint16_t>(local)};
              assert(port == 0 || port == bound_port);
              this->port_.store(bound_port, std::memory_order_release);
            });
      }

      // Nothing was bound, so there is nothing for a stop to close, and an app
      // whose context could not be built has no `preOpen` or `close` to offer
      // either
      if (!listening) {
        this->refuse();
        return nullptr;
      }

      // Install preOpen for round-robin load balancing before
      // signaling readiness, so no connections arrive without
      // the hook active
      app->preOpen(HTTPServer::load_balance);
      return app.release();
    } catch (...) {
      this->refuse();
      return nullptr;
    }
  }

  // Cannot fail, which is what keeps a server from being left half standing. A
  // worker that threw its way out before arriving on the barrier would leave
  // whoever waits on it waiting for a worker that no longer exists, so a
  // worker that cannot be built arrives anyway and says so
  auto work(const unsigned int index, const std::uint16_t port) noexcept
      -> void {
    // What `load_balance` has to find its way back through, since the hook
    // uWebSockets takes is a plain function pointer carrying nothing of its
    // own. A worker thread serves one server for as long as it lives
    HTTPServer::current = this;

    auto *app{this->build(port)};
    this->apps_[index].store(app, std::memory_order_release);
    this->setup_barrier_.arrive_and_wait();

    if (app != nullptr) {
      app->run();
    }

    // `load_balance` only ever runs from inside a loop callback, so a worker
    // that has come back out of its loop is not in it. Waiting here until
    // every worker is out means no worker can still be holding the app of
    // another by the time any of them is freed, which is what lets the accept
    // path read `apps_` without taking a lock
    this->teardown_barrier_.arrive_and_wait();

    if (app != nullptr) {
      // An app is linked into the loop of the thread that ran it and has to be
      // torn down from that same thread. Under the teardown lock, so that a
      // stop cannot be holding this pointer and about to defer a close onto it
      const std::scoped_lock guard{this->teardown_mutex_};
      this->apps_[index].store(nullptr, std::memory_order_release);
      delete app;
    }

    this->workers_alive_.fetch_sub(1, std::memory_order_release);
  }

  // What the hook hands back to decline a descriptor, as the loop adopts one
  // only when offered the very value it passed in. A declined descriptor is
  // left to whoever declined it, so every path answering this either hands it
  // on or closes it. Every bit set is the descriptor type's own out-of-band
  // value on any platform, where a bare -1 would rest on that type being
  // signed
  static constexpr LIBUS_SOCKET_DESCRIPTOR NOT_ADOPTED{
      ~LIBUS_SOCKET_DESCRIPTOR{}};

  static auto load_balance(struct us_socket_context_t *,
                           LIBUS_SOCKET_DESCRIPTOR descriptor, char *, int)
      -> LIBUS_SOCKET_DESCRIPTOR {
    auto *server{HTTPServer::current};
    assert(server != nullptr);

    // Drop new accepts once shutdown has been requested. The kernel
    // can hand us connections for a short window before listen
    // sockets actually close, and dispatching them to apps that are
    // about to disappear is wasted work. Dropping one means closing it, or the
    // peer is left waiting on a connection nobody is ever going to read
    if (server->should_stop_.load(std::memory_order_acquire)) {
      bsd_close_socket(descriptor);
      return HTTPServer::NOT_ADOPTED;
    }

    // No lock here, and none is needed. Reaching this point means this
    // worker's loop is still running the callback that led here, so the
    // teardown barrier in `work` has not let anybody through to free an app
    const auto target{
        server->round_robin_.fetch_add(1, std::memory_order_relaxed) %
        server->concurrency_};
    auto *receiving_app{server->apps_[target].load(std::memory_order_acquire)};
    if (receiving_app == nullptr) {
      bsd_close_socket(descriptor);
      return HTTPServer::NOT_ADOPTED;
    }

    receiving_app->getLoop()->defer([descriptor, receiving_app] -> void {
      receiving_app->adoptSocket(descriptor);
    });
    return HTTPServer::NOT_ADOPTED;
  }

  static inline thread_local HTTPServer *current{nullptr};

  const unsigned int concurrency_;
  const RequestHandler on_request_;
  std::latch setup_barrier_;
  std::latch teardown_barrier_;
  // NOLINTNEXTLINE(modernize-avoid-c-arrays)
  const std::unique_ptr<std::atomic<uWS::SSLApp *>[]> apps_;
  std::vector<std::unique_ptr<std::thread>> threads_;
  std::mutex setup_mutex_;
  std::mutex teardown_mutex_;
  std::atomic<std::uint16_t> port_{0};
  std::atomic<unsigned int> setup_failures_{0};
  std::atomic<unsigned int> round_robin_{0};
  std::atomic<unsigned int> workers_alive_{0};
  std::atomic<bool> should_stop_{false};
  bool stopped_{false};
};

} // namespace sourcemeta::one

#endif
