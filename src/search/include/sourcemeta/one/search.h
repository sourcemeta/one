#ifndef SOURCEMETA_ONE_SEARCH_H_
#define SOURCEMETA_ONE_SEARCH_H_

#ifndef SOURCEMETA_ONE_SEARCH_EXPORT
#include <sourcemeta/one/search_export.h>
#endif

#include <sourcemeta/core/io.h>
#include <sourcemeta/core/json.h>
#include <sourcemeta/one/shared.h>

#include <cstddef>     // std::size_t
#include <cstdint>     // std::uint8_t
#include <filesystem>  // std::filesystem::path
#include <functional>  // std::function
#include <memory>      // std::unique_ptr
#include <string>      // std::string
#include <string_view> // std::string_view
#include <vector>      // std::vector

namespace sourcemeta::one {

struct SearchEntry {
  std::string path;
  std::string identifier;
  std::string title;
  std::string description;
  std::uint8_t health;
  std::uint8_t priority;
  std::uint64_t bytes_raw;
  std::uint64_t bytes_bundled;
  LeafKind kind;
};

struct SearchListEntry {
  std::string_view path;
  std::string_view identifier;
  std::string_view title;
  std::string_view description;
  std::uint64_t bytes_raw;
  std::uint64_t bytes_bundled;
  std::uint8_t priority;
  std::uint8_t health;
  LeafKind kind;
};

#pragma pack(push, 1)

struct SearchIndexHeader {
  std::uint32_t entry_count;
  std::uint32_t records_offset;
};

struct SearchRecordHeader {
  std::uint16_t path_length;
  std::uint16_t identifier_length;
  std::uint16_t title_length;
  std::uint16_t description_length;
  std::uint64_t bytes_raw;
  std::uint64_t bytes_bundled;
  std::uint8_t priority;
  std::uint8_t health;
  std::uint8_t kind;
};

#pragma pack(pop)

// The catalog ranks every kind together, since what a caller searches for is
// a resource rather than a kind of one. Ranking is fixed and intentionally not
// configurable: higher-priority entries come first, then entries with richer
// metadata, then healthier ones. The scope narrows which fields are searched,
// and the kinds narrow which of them answer at all
inline constexpr std::uint8_t SEARCH_SCOPE_PATH{0b001};
inline constexpr std::uint8_t SEARCH_SCOPE_TITLE{0b010};
inline constexpr std::uint8_t SEARCH_SCOPE_DESCRIPTION{0b100};

inline constexpr std::uint8_t SEARCH_KIND_SCHEMA{0b01};
inline constexpr std::uint8_t SEARCH_KIND_OPENAPI{0b10};
inline constexpr std::uint8_t SEARCH_KIND_ANY{SEARCH_KIND_SCHEMA |
                                              SEARCH_KIND_OPENAPI};

SOURCEMETA_ONE_SEARCH_EXPORT
auto make_search(std::vector<SearchEntry> &&entries)
    -> std::vector<std::uint8_t>;

SOURCEMETA_ONE_SEARCH_EXPORT
auto search(const std::uint8_t *payload, std::size_t payload_size,
            std::string_view query, std::size_t limit, std::uint8_t scope,
            std::uint8_t kinds = SEARCH_KIND_ANY) -> sourcemeta::core::JSON;

class SOURCEMETA_ONE_SEARCH_EXPORT SearchView {
public:
  explicit SearchView(const std::filesystem::path &path);
  ~SearchView();

  SearchView(const SearchView &) = delete;
  SearchView(SearchView &&) = delete;
  auto operator=(const SearchView &) -> SearchView & = delete;
  auto operator=(SearchView &&) -> SearchView & = delete;

  auto search(std::string_view query, std::size_t limit, std::uint8_t scope,
              std::uint8_t kinds = SEARCH_KIND_ANY) -> sourcemeta::core::JSON;

  auto count() -> std::size_t;
  auto at(std::size_t index) -> SearchListEntry;
  auto for_each(std::size_t offset, std::size_t count,
                const std::function<void(const SearchListEntry &)> &callback)
      -> void;

private:
  std::unique_ptr<sourcemeta::core::FileView> view_;
  const std::uint8_t *payload_{nullptr};
  std::size_t payload_size_{0};
};

} // namespace sourcemeta::one

#endif
