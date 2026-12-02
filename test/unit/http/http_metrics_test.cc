#include <sourcemeta/core/test.h>
#include <sourcemeta/one/http_metrics.h>

#include <array>   // std::array
#include <cstdint> // std::uint8_t, std::uint16_t, std::uint64_t

namespace {

using Buckets =
    std::array<std::uint64_t, sourcemeta::one::HTTPMetrics::BUCKET_COUNT + 1>;

// What every bucket of a handler nothing was counted against holds
constexpr Buckets NOTHING{};

} // namespace

TEST(a_fresh_instance_counts_nothing) {
  const sourcemeta::one::HTTPMetrics metrics;
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.in_flight, std::uint64_t{0});
  EXPECT_EQ(snapshot.dropped, std::uint64_t{0});
  EXPECT_TRUE(snapshot.requests.empty());
  EXPECT_TRUE(snapshot.buckets.empty());
  EXPECT_TRUE(snapshot.sums.empty());
}

TEST(start_sizes_the_tables_to_the_handler_count) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(3);
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.buckets.size(), 3u);
  EXPECT_EQ(snapshot.sums.size(), 3u);
  EXPECT_EQ(snapshot.buckets[0], NOTHING);
  EXPECT_EQ(snapshot.buckets[1], NOTHING);
  EXPECT_EQ(snapshot.buckets[2], NOTHING);
  EXPECT_DOUBLE_EQ(snapshot.sums[0], 0.0);
  EXPECT_DOUBLE_EQ(snapshot.sums[1], 0.0);
  EXPECT_DOUBLE_EQ(snapshot.sums[2], 0.0);
}

TEST(enter_raises_the_in_flight_count) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.enter();
  metrics.enter();
  metrics.enter();
  EXPECT_EQ(metrics.snapshot().in_flight, std::uint64_t{3});
}

TEST(abandon_lowers_the_in_flight_count_without_attributing) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.enter();
  metrics.enter();
  metrics.abandon();
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.in_flight, std::uint64_t{1});
  EXPECT_TRUE(snapshot.requests.empty());
  EXPECT_EQ(snapshot.buckets[0], NOTHING);
}

TEST(observe_attributes_a_request_to_a_handler_and_status) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(2);
  metrics.enter();
  metrics.observe(1, 200, 0.002);
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.in_flight, std::uint64_t{0});
  EXPECT_EQ(snapshot.requests.size(), 1u);
  EXPECT_EQ(snapshot.requests.front().handler, std::uint8_t{1});
  EXPECT_EQ(snapshot.requests.front().status, std::uint16_t{200});
  EXPECT_EQ(snapshot.requests.front().count, std::uint64_t{1});
}

TEST(observe_counts_one_handler_answering_one_way_together) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 0.001);
  metrics.observe(0, 200, 0.001);
  metrics.observe(0, 200, 0.001);
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.requests.size(), 1u);
  EXPECT_EQ(snapshot.requests.front().count, std::uint64_t{3});
}

TEST(observe_keeps_one_status_apart_from_another) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 0.001);
  metrics.observe(0, 404, 0.001);
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.requests.size(), 2u);
  EXPECT_EQ(snapshot.requests[0].status, std::uint16_t{200});
  EXPECT_EQ(snapshot.requests[1].status, std::uint16_t{404});
}

TEST(the_snapshot_orders_entries_by_handler_then_status) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(2);
  metrics.observe(1, 500, 0.001);
  metrics.observe(0, 404, 0.001);
  metrics.observe(1, 200, 0.001);
  metrics.observe(0, 200, 0.001);
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.requests.size(), 4u);
  EXPECT_EQ(snapshot.requests[0].handler, std::uint8_t{0});
  EXPECT_EQ(snapshot.requests[0].status, std::uint16_t{200});
  EXPECT_EQ(snapshot.requests[1].handler, std::uint8_t{0});
  EXPECT_EQ(snapshot.requests[1].status, std::uint16_t{404});
  EXPECT_EQ(snapshot.requests[2].handler, std::uint8_t{1});
  EXPECT_EQ(snapshot.requests[2].status, std::uint16_t{200});
  EXPECT_EQ(snapshot.requests[3].handler, std::uint8_t{1});
  EXPECT_EQ(snapshot.requests[3].status, std::uint16_t{500});
}

TEST(a_request_no_handler_answered_is_counted_without_being_attributed) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.enter();
  metrics.observe(255, 503, 0.001);
  const auto snapshot{metrics.snapshot()};
  EXPECT_EQ(snapshot.in_flight, std::uint64_t{0});
  EXPECT_TRUE(snapshot.requests.empty());
  EXPECT_DOUBLE_EQ(snapshot.sums[0], 0.0);
  EXPECT_EQ(snapshot.buckets[0], NOTHING);
}

// An observation landing exactly on a boundary belongs to the bucket that
// boundary names, which is what makes the boundaries upper bounds rather than
// the thresholds a request has to beat
TEST(an_observation_on_a_boundary_lands_in_the_bucket_it_names) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 0.0001);
  metrics.observe(0, 200, 0.00025);
  metrics.observe(0, 200, 0.0005);
  metrics.observe(0, 200, 0.001);
  metrics.observe(0, 200, 0.0025);
  metrics.observe(0, 200, 0.005);
  metrics.observe(0, 200, 0.01);
  metrics.observe(0, 200, 0.05);
  metrics.observe(0, 200, 0.25);
  metrics.observe(0, 200, 1.0);

  const Buckets expected{{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0}};
  EXPECT_EQ(metrics.snapshot().buckets[0], expected);
}

TEST(an_observation_under_every_boundary_lands_in_the_first_bucket) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 0.00001);

  const Buckets expected{{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
  EXPECT_EQ(metrics.snapshot().buckets[0], expected);
}

TEST(an_observation_between_boundaries_lands_in_the_upper_one) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 0.0002);

  const Buckets expected{{0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
  EXPECT_EQ(metrics.snapshot().buckets[0], expected);
}

TEST(an_observation_over_every_boundary_lands_in_the_last_bucket) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 2.0);

  const Buckets expected{{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}};
  EXPECT_EQ(metrics.snapshot().buckets[0], expected);
}

TEST(sums_accumulate_the_seconds_every_observation_took) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(2);
  metrics.observe(0, 200, 0.25);
  metrics.observe(0, 200, 0.5);
  metrics.observe(1, 200, 0.125);
  const auto snapshot{metrics.snapshot()};
  EXPECT_DOUBLE_EQ(snapshot.sums[0], 0.75);
  EXPECT_DOUBLE_EQ(snapshot.sums[1], 0.125);
}

TEST(more_answered_than_entered_reads_as_nothing_in_flight) {
  sourcemeta::one::HTTPMetrics metrics;
  metrics.start(1);
  metrics.observe(0, 200, 0.001);
  metrics.abandon();
  EXPECT_EQ(metrics.snapshot().in_flight, std::uint64_t{0});
}
