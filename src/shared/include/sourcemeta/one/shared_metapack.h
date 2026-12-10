#ifndef SOURCEMETA_ONE_SHARED_METAPACK_H
#define SOURCEMETA_ONE_SHARED_METAPACK_H

#include <sourcemeta/core/metapack.h>
#include <sourcemeta/one/shared_leaf.h>

#include <cassert>     // assert
#include <cstdint>     // std::uint8_t, std::uint16_t
#include <cstring>     // std::memcpy
#include <limits>      // std::numeric_limits
#include <optional>    // std::optional, std::nullopt
#include <span>        // std::span
#include <string_view> // std::string_view
#include <vector>      // std::vector

namespace sourcemeta::one {

#pragma pack(push, 1)

// The extension area of every leaf-scoped artifact begins with this
struct MetapackLeafExtension {
  LeafKind kind;
};

// The extension area of an artifact holding a schema, which is where the
// dialect lives for a schema whose dialect reserves no keyword to declare one.
// The dialect follows the layout, as many bytes as it declares
struct MetapackSchemaExtension {
  MetapackLeafExtension leaf;
  std::uint16_t dialect_length;
};

// The extension area of an artifact holding an OpenAPI description, which is
// where the schema describing the document lives for a revision this instance
// publishes one for. The identifier follows the layout, as many bytes as it
// declares
struct MetapackOpenAPIExtension {
  MetapackLeafExtension leaf;
  std::uint16_t describedby_length;
};

#pragma pack(pop)

static_assert(sizeof(MetapackLeafExtension) == 1,
              "The tag is read where it lies, ahead of a layout that is only "
              "safe to read once it has been matched");
static_assert(sizeof(MetapackSchemaExtension) == 3,
              "The layout is part of the format, so moving, resizing or "
              "adding a field means every artifact has to be written again");
static_assert(sizeof(MetapackOpenAPIExtension) == 3,
              "The layout is part of the format, so moving, resizing or "
              "adding a field means every artifact has to be written again");

// What a leaf-scoped artifact holds, or nothing at all for an extension area
// too small to say. This is the one read that asks rather than asserts, for a
// caller whose next step is what the answer decides
[[nodiscard]] inline auto
metapack_leaf_kind(const std::span<const std::uint8_t> extension)
    -> std::optional<LeafKind> {
  const auto *leaf{
      sourcemeta::core::metapack_extension_as<MetapackLeafExtension>(
          extension)};
  if (leaf == nullptr) {
    return std::nullopt;
  }

  return leaf->kind;
}

// The extension area as the layout that the given kind lays out, or nothing
// when it holds another kind or is too small to hold that layout at all. Every
// read of a leaf-scoped extension goes through here, so that a layout is never
// read off an artifact that holds something else
template <typename T>
[[nodiscard]] auto
metapack_leaf_extension_as(const std::span<const std::uint8_t> extension,
                           const LeafKind kind) -> const T * {
  const auto *leaf{
      sourcemeta::core::metapack_extension_as<MetapackLeafExtension>(
          extension)};
  if (leaf == nullptr || leaf->kind != kind) {
    return nullptr;
  }

  return sourcemeta::core::metapack_extension_as<T>(extension);
}

// The extension area of an artifact holding a schema of the given dialect
[[nodiscard]] inline auto
make_metapack_schema_extension(const std::string_view dialect)
    -> std::vector<std::uint8_t> {
  assert(dialect.size() <= std::numeric_limits<std::uint16_t>::max());
  std::vector<std::uint8_t> result;
  result.resize(sizeof(MetapackSchemaExtension) + dialect.size());
  MetapackSchemaExtension layout{};
  layout.leaf.kind = LeafKind::Schema;
  layout.dialect_length = static_cast<std::uint16_t>(dialect.size());
  std::memcpy(result.data(), &layout, sizeof(layout));
  std::memcpy(result.data() + sizeof(layout), dialect.data(), dialect.size());
  return result;
}

// The extension area of an artifact holding an OpenAPI description that the
// given schema describes
[[nodiscard]] inline auto
make_metapack_openapi_extension(const std::string_view describedby)
    -> std::vector<std::uint8_t> {
  assert(describedby.size() <= std::numeric_limits<std::uint16_t>::max());
  std::vector<std::uint8_t> result;
  result.resize(sizeof(MetapackOpenAPIExtension) + describedby.size());
  MetapackOpenAPIExtension layout{};
  layout.leaf.kind = LeafKind::OpenAPI;
  layout.describedby_length = static_cast<std::uint16_t>(describedby.size());
  std::memcpy(result.data(), &layout, sizeof(layout));
  std::memcpy(result.data() + sizeof(layout), describedby.data(),
              describedby.size());
  return result;
}

// The extension area of an artifact that records the kind of leaf it belongs
// to and nothing else. Both kinds of leaf write some artifacts under one
// filename, and this tag is what tells those apart
[[nodiscard]] inline auto make_metapack_leaf_extension(const LeafKind kind)
    -> std::vector<std::uint8_t> {
  std::vector<std::uint8_t> result;
  result.resize(sizeof(MetapackLeafExtension));
  const MetapackLeafExtension layout{.kind = kind};
  std::memcpy(result.data(), &layout, sizeof(layout));
  return result;
}

// The dialect an artifact records alongside its contents, or nothing at all
// for an extension area that holds no schema
[[nodiscard]] inline auto
metapack_schema_dialect(const std::span<const std::uint8_t> extension)
    -> std::string_view {
  const auto *layout{metapack_leaf_extension_as<MetapackSchemaExtension>(
      extension, LeafKind::Schema)};
  if (layout == nullptr || layout->dialect_length == 0 ||
      sizeof(MetapackSchemaExtension) + layout->dialect_length >
          extension.size()) {
    return {};
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return {reinterpret_cast<const char *>(extension.data() +
                                         sizeof(MetapackSchemaExtension)),
          layout->dialect_length};
}

// The schema an artifact records as describing the OpenAPI description it
// holds, or nothing at all for an extension area that names none
[[nodiscard]] inline auto
metapack_openapi_describedby(const std::span<const std::uint8_t> extension)
    -> std::string_view {
  const auto *layout{metapack_leaf_extension_as<MetapackOpenAPIExtension>(
      extension, LeafKind::OpenAPI)};
  if (layout == nullptr || layout->describedby_length == 0 ||
      sizeof(MetapackOpenAPIExtension) + layout->describedby_length >
          extension.size()) {
    return {};
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return {reinterpret_cast<const char *>(extension.data() +
                                         sizeof(MetapackOpenAPIExtension)),
          layout->describedby_length};
}

} // namespace sourcemeta::one

#endif
