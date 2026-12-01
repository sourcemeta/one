#include <sourcemeta/core/http.h>
#include <sourcemeta/core/test.h>
#include <sourcemeta/one/http_error.h>
#include <sourcemeta/one/http_server.h>

#include <chrono>      // std::chrono::milliseconds
#include <cstdint>     // std::uint16_t
#include <memory>      // std::unique_ptr, std::make_unique
#include <stdexcept>   // std::runtime_error
#include <string>      // std::string, std::to_string
#include <string_view> // std::string_view

namespace {

auto fetch(const std::uint16_t port, const std::string_view path,
           const sourcemeta::core::HTTPMethod method =
               sourcemeta::core::HTTPMethod::GET)
    -> sourcemeta::core::HTTPResponse {
  sourcemeta::core::HTTPSystemRequest request{
      "http://127.0.0.1:" + std::to_string(port) + std::string{path}, method};
  request.connect_timeout(std::chrono::milliseconds{2000});
  request.timeout(std::chrono::milliseconds{5000});
  return request.send();
}

auto answer_hello(sourcemeta::one::HTTPRequest &request,
                  sourcemeta::one::HTTPResponse &response) -> void {
  response.write_status(sourcemeta::core::HTTP_STATUS_OK);
  response.write_header("content-type", "text/plain");
  response.send(request, "hello", sourcemeta::one::Encoding::Identity);
  request.observation().record(sourcemeta::core::HTTP_STATUS_OK.code);
}

// A port that is free right now, found by letting the kernel pick one and
// giving it straight back. Several workers need a port somebody named, and
// nothing else here can say which of those are free
auto free_port() -> std::uint16_t {
  const sourcemeta::one::HTTPServer probe{0, 1, answer_hello};
  return probe.port();
}

// A server on a port somebody named, where the name comes from whatever was
// free a moment ago. Nothing holds that port in between, so something else can
// take it first, and the kernel names a different one when asked again
auto serve_on_a_free_port(const unsigned int concurrency)
    -> std::unique_ptr<sourcemeta::one::HTTPServer> {
  try {
    return std::make_unique<sourcemeta::one::HTTPServer>(
        free_port(), concurrency, answer_hello);
  } catch (const sourcemeta::one::HTTPServerListenError &) {
    return std::make_unique<sourcemeta::one::HTTPServer>(
        free_port(), concurrency, answer_hello);
  }
}

} // namespace

TEST(answers_with_the_status_headers_and_body_given) {
  const sourcemeta::one::HTTPServer server{0, 1, answer_hello};

  const auto response{fetch(server.port(), "/anything")};
  EXPECT_EQ(response.status.code, sourcemeta::core::HTTP_STATUS_OK.code);
  EXPECT_EQ(response.body, "hello");
  EXPECT_EQ(
      sourcemeta::core::http_header_find(response.headers, "content-type"),
      "text/plain");
}

TEST(a_port_nobody_named_is_resolved_and_reported) {
  const sourcemeta::one::HTTPServer server{0, 1, answer_hello};
  EXPECT_GT(server.port(), std::uint16_t{0});
  EXPECT_TRUE(server.running());
}

TEST(two_servers_stand_up_beside_each_other_on_their_own_ports) {
  const sourcemeta::one::HTTPServer first{0, 1, answer_hello};
  const sourcemeta::one::HTTPServer second{0, 1, answer_hello};
  EXPECT_NE(first.port(), second.port());
  EXPECT_EQ(fetch(first.port(), "/anything").body, "hello");
  EXPECT_EQ(fetch(second.port(), "/anything").body, "hello");
}

TEST(every_path_and_method_reaches_the_handler) {
  const sourcemeta::one::HTTPServer server{
      0, 1,
      [](sourcemeta::one::HTTPRequest &request,
         sourcemeta::one::HTTPResponse &response) -> void {
        const auto echo{std::string{request.method()} + " " +
                        std::string{request.path()}};
        response.write_status(sourcemeta::core::HTTP_STATUS_OK);
        response.send(request, echo, sourcemeta::one::Encoding::Identity);
        request.observation().record(sourcemeta::core::HTTP_STATUS_OK.code);
      }};

  EXPECT_EQ(fetch(server.port(), "/one").body, "get /one");
  EXPECT_EQ(fetch(server.port(), "/two/three").body, "get /two/three");
  EXPECT_EQ(
      fetch(server.port(), "/one", sourcemeta::core::HTTPMethod::POST).body,
      "post /one");
  EXPECT_EQ(
      fetch(server.port(), "/one", sourcemeta::core::HTTPMethod::PUT).body,
      "put /one");
  EXPECT_EQ(
      fetch(server.port(), "/one", sourcemeta::core::HTTPMethod::DELETE).body,
      "delete /one");
  EXPECT_EQ(
      fetch(server.port(), "/one", sourcemeta::core::HTTPMethod::PATCH).body,
      "patch /one");
  EXPECT_EQ(
      fetch(server.port(), "/one", sourcemeta::core::HTTPMethod::OPTIONS).body,
      "options /one");
}

// Naming a port is what sets SO_REUSEPORT, so this one can stand beside a
// server already holding it rather than having to find a port nothing holds,
// which is also what keeps the assertion below free of a race
TEST(a_port_somebody_named_is_reported_as_given) {
  const auto holder{serve_on_a_free_port(1)};
  const sourcemeta::one::HTTPServer server{holder->port(), 1, answer_hello};
  EXPECT_EQ(server.port(), holder->port());
}

// Several workers share one named port, and whichever accepts hands the
// connection on through `load_balance`. A port is named here rather than asked
// for, since the kernel would give each worker a different one
TEST(several_workers_all_answer_on_one_named_port) {
  const auto server{serve_on_a_free_port(4)};
  const auto port{server->port()};
  EXPECT_GT(port, std::uint16_t{0});
  EXPECT_TRUE(server->running());

  // One request per worker and then some, so that a round robin handing a
  // connection to a worker that cannot serve it would be caught
  EXPECT_EQ(fetch(port, "/anything").body, "hello");
  EXPECT_EQ(fetch(port, "/anything").body, "hello");
  EXPECT_EQ(fetch(port, "/anything").body, "hello");
  EXPECT_EQ(fetch(port, "/anything").body, "hello");
  EXPECT_EQ(fetch(port, "/anything").body, "hello");
  EXPECT_EQ(fetch(port, "/anything").body, "hello");
}

TEST(head_omits_the_body_the_matching_get_would_carry) {
  const sourcemeta::one::HTTPServer server{0, 1, answer_hello};

  const auto response{
      fetch(server.port(), "/anything", sourcemeta::core::HTTPMethod::HEAD)};
  EXPECT_EQ(response.status.code, sourcemeta::core::HTTP_STATUS_OK.code);
  EXPECT_TRUE(response.body.empty());
  EXPECT_EQ(
      sourcemeta::core::http_header_find(response.headers, "content-length"),
      "5");
}

TEST(a_handler_that_throws_answers_with_an_empty_500) {
  const sourcemeta::one::HTTPServer server{
      0, 1,
      [](sourcemeta::one::HTTPRequest &, sourcemeta::one::HTTPResponse &)
          -> void { throw std::runtime_error{"handler failed"}; }};

  const auto response{fetch(server.port(), "/anything")};
  EXPECT_EQ(response.status.code,
            sourcemeta::core::HTTP_STATUS_INTERNAL_SERVER_ERROR.code);
  EXPECT_TRUE(response.body.empty());
}

TEST(a_stopped_server_stops_answering) {
  sourcemeta::one::HTTPServer server{0, 1, answer_hello};
  const auto port{server.port()};
  EXPECT_EQ(fetch(port, "/anything").body, "hello");

  server.stop();
  EXPECT_FALSE(server.running());

  try {
    [[maybe_unused]] const auto response{fetch(port, "/anything")};
    FAIL();
  } catch (const sourcemeta::core::HTTPTimeoutError &) {
    // Nothing is listening, so the connection is refused outright. Waiting
    // for an answer that never comes would mean the port was still taken
    FAIL();
  } catch (const sourcemeta::core::HTTPError &error) {
    EXPECT_EQ(sourcemeta::core::http_method_string(error.method()), "GET");
    EXPECT_EQ(error.url(),
              "http://127.0.0.1:" + std::to_string(port) + "/anything");
  }
}

TEST(stopping_a_stopped_server_says_nothing_the_second_time) {
  sourcemeta::one::HTTPServer server{0, 1, answer_hello};
  server.stop();
  server.stop();
  EXPECT_FALSE(server.running());
}

TEST(a_port_nobody_named_is_refused_for_more_than_one_worker) {
  try {
    [[maybe_unused]] const sourcemeta::one::HTTPServer server{0, 2,
                                                              answer_hello};
    FAIL();
  } catch (const sourcemeta::one::HTTPServerConcurrencyError &error) {
    EXPECT_EQ(error.concurrency(), 2U);
    EXPECT_STREQ(error.what(),
                 "A server that asks for any free port must have one worker");
  }
}

// A port resolved from any free one is bound without SO_REUSEPORT, since
// uSockets only sets it for a port somebody named. That is what makes a second
// attempt at the same port fail predictably enough to assert on. A port that
// was named is shareable by design, and two servers on one are not an error
TEST(a_port_that_cannot_be_bound_is_refused) {
  const sourcemeta::one::HTTPServer holder{0, 1, answer_hello};
  const auto taken{holder.port()};

  try {
    [[maybe_unused]] const sourcemeta::one::HTTPServer second{taken, 1,
                                                              answer_hello};
    FAIL();
  } catch (const sourcemeta::one::HTTPServerListenError &error) {
    EXPECT_EQ(error.port(), taken);
    EXPECT_STREQ(error.what(), "Could not listen on the given port");
  }
}
