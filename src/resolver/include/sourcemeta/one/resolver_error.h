#ifndef SOURCEMETA_ONE_RESOLVER_ERROR_H_
#define SOURCEMETA_ONE_RESOLVER_ERROR_H_

#include <sourcemeta/core/error.h>
#include <sourcemeta/core/json.h>
#include <sourcemeta/core/jsonpointer.h>

#include <filesystem> // std::filesystem::path
#include <utility>    // std::move

namespace sourcemeta::one {

// A collection may serve a resource of any kind, so this message names none,
// and a file that holds no object cannot be any of them
class ResolverNotAResourceError : public sourcemeta::core::Error {
public:
  ResolverNotAResourceError(std::filesystem::path path)
      : sourcemeta::core::Error{"The file does not contain a valid resource"},
        path_{std::move(path)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

private:
  std::filesystem::path path_;
};

// A schema that declares no dialect and whose collection names none for it
// leaves nothing to measure it against
class ResolverUnknownDialectError : public sourcemeta::core::Error {
public:
  ResolverUnknownDialectError(std::filesystem::path path)
      : sourcemeta::core::Error{"Could not determine the dialect of the "
                                "schema"},
        path_{std::move(path)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

private:
  std::filesystem::path path_;
};

// A boolean is a valid JSON Schema, but every schema in a catalog is addressed
// by an identifier and described by metadata that only an object can carry
class ResolverBooleanSchemaError : public sourcemeta::core::Error {
public:
  ResolverBooleanSchemaError(std::filesystem::path path)
      : sourcemeta::core::Error{"The schema must be an object"},
        path_{std::move(path)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

private:
  std::filesystem::path path_;
};

// A file declaring an `openapi` member is an OpenAPI description by the only
// test the specification gives, whichever revision it names, so one naming a
// revision this build cannot read is one it cannot serve rather than a schema
class ResolverUnsupportedOpenAPIVersionError : public sourcemeta::core::Error {
public:
  ResolverUnsupportedOpenAPIVersionError(std::filesystem::path path,
                                         sourcemeta::core::JSON::String version)
      : sourcemeta::core::Error{"The OpenAPI description declares a revision "
                                "that is not supported"},
        path_{std::move(path)}, version_{std::move(version)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto version() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->version_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String version_;
};

// A reference of an OpenAPI description that reaches neither a position it
// holds nor a document this catalog does. Nothing about this one turns on what
// this version supports, so it reads the way an unresolvable reference of a
// schema already does
class ResolverUnresolvableOpenAPIReferenceError
    : public sourcemeta::core::Error {
public:
  ResolverUnresolvableOpenAPIReferenceError(
      std::filesystem::path path, sourcemeta::core::JSON::String reference,
      sourcemeta::core::Pointer location)
      : sourcemeta::core::Error{"Could not resolve a reference in the OpenAPI "
                                "description"},
        path_{std::move(path)}, reference_{std::move(reference)},
        location_{std::move(location)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  // The reference that resolves nowhere, as the OpenAPI description spells it.
  // Empty where it was measured incomplete without one place being named for
  // it, since nothing is named that the author did not write
  [[nodiscard]] auto reference() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->reference_;
  }

  // Where the member that spells it sits
  [[nodiscard]] auto location() const noexcept
      -> const sourcemeta::core::Pointer & {
    return this->location_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String reference_;
  sourcemeta::core::Pointer location_;
};

// An OpenAPI description is served whole rather than as schemas of its own, so
// a schema whose reference reaches one finds no schema at the far end
class ResolverSchemaReferenceToOpenAPIError : public sourcemeta::core::Error {
public:
  ResolverSchemaReferenceToOpenAPIError(
      std::filesystem::path path, sourcemeta::core::JSON::String reference,
      sourcemeta::core::Pointer location)
      : sourcemeta::core::Error{"A schema cannot reference an OpenAPI "
                                "description"},
        path_{std::move(path)}, reference_{std::move(reference)},
        location_{std::move(location)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  // What the reference resolves to, which is the identity this instance serves
  // the description as, followed by the fragment the reference named
  [[nodiscard]] auto reference() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->reference_;
  }

  // Where the member that spells it sits
  [[nodiscard]] auto location() const noexcept
      -> const sourcemeta::core::Pointer & {
    return this->location_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String reference_;
  sourcemeta::core::Pointer location_;
};

// A dialect is named by a schema that describes schemas, and an OpenAPI
// description is no schema at all
class ResolverSchemaDialectIsOpenAPIError : public sourcemeta::core::Error {
public:
  ResolverSchemaDialectIsOpenAPIError(std::filesystem::path path,
                                      sourcemeta::core::JSON::String identifier)
      : sourcemeta::core::Error{"A schema cannot declare an OpenAPI "
                                "description as its dialect"},
        path_{std::move(path)}, identifier_{std::move(identifier)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  // The identity the dialect names, as this instance serves it
  [[nodiscard]] auto identifier() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->identifier_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String identifier_;
};

// The output directory belongs to the indexer, so a recorded artifact that is
// gone from disk means something else modified the directory, which is the one
// assumption the build cannot recover from on its own
class ResolverMissingCachedArtifactError : public sourcemeta::core::Error {
public:
  ResolverMissingCachedArtifactError(std::filesystem::path path)
      : sourcemeta::core::Error{"The build state references an artifact that "
                                "no longer exists on disk"},
        path_{std::move(path)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

private:
  std::filesystem::path path_;
};

class ResolverOutsideBaseError : public sourcemeta::core::Error {
public:
  ResolverOutsideBaseError(std::filesystem::path path,
                           sourcemeta::core::JSON::String uri,
                           sourcemeta::core::JSON::String base)
      : sourcemeta::core::Error{"The identifier is not relative to the "
                                "corresponding base"},
        path_{std::move(path)}, uri_{std::move(uri)}, base_{std::move(base)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto uri() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->uri_;
  }

  [[nodiscard]] auto base() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->base_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String uri_;
  sourcemeta::core::JSON::String base_;
};

class ResolverUnknownTargetError : public sourcemeta::core::Error {
public:
  ResolverUnknownTargetError(std::filesystem::path path,
                             sourcemeta::core::JSON::String uri,
                             std::filesystem::path target)
      : sourcemeta::core::Error{"The resolve target does not exist"},
        path_{std::move(path)}, uri_{std::move(uri)},
        target_{std::move(target)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto uri() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->uri_;
  }

  [[nodiscard]] auto target() const noexcept -> const std::filesystem::path & {
    return this->target_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String uri_;
  std::filesystem::path target_;
};

class ResolverTargetNotAFileError : public sourcemeta::core::Error {
public:
  ResolverTargetNotAFileError(std::filesystem::path path,
                              sourcemeta::core::JSON::String uri,
                              std::filesystem::path target)
      : sourcemeta::core::Error{"The resolve target is not a file"},
        path_{std::move(path)}, uri_{std::move(uri)},
        target_{std::move(target)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto uri() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->uri_;
  }

  [[nodiscard]] auto target() const noexcept -> const std::filesystem::path & {
    return this->target_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String uri_;
  std::filesystem::path target_;
};

class ResolverTargetNotAResourceError : public sourcemeta::core::Error {
public:
  ResolverTargetNotAResourceError(std::filesystem::path path,
                                  sourcemeta::core::JSON::String uri,
                                  std::filesystem::path target)
      : sourcemeta::core::Error{"The resolve target is not a valid resource"},
        path_{std::move(path)}, uri_{std::move(uri)},
        target_{std::move(target)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto uri() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->uri_;
  }

  [[nodiscard]] auto target() const noexcept -> const std::filesystem::path & {
    return this->target_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String uri_;
  std::filesystem::path target_;
};

class ResolverUnmountedTargetError : public sourcemeta::core::Error {
public:
  ResolverUnmountedTargetError(std::filesystem::path path,
                               sourcemeta::core::JSON::String uri,
                               std::filesystem::path target)
      : sourcemeta::core::Error{"The resolve target is not served by any "
                                "schema collection"},
        path_{std::move(path)}, uri_{std::move(uri)},
        target_{std::move(target)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto uri() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->uri_;
  }

  [[nodiscard]] auto target() const noexcept -> const std::filesystem::path & {
    return this->target_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String uri_;
  std::filesystem::path target_;
};

class ResolverAmbiguousTargetError : public sourcemeta::core::Error {
public:
  ResolverAmbiguousTargetError(std::filesystem::path path,
                               sourcemeta::core::JSON::String uri,
                               std::filesystem::path target)
      : sourcemeta::core::Error{"The resolve target is part of more than one "
                                "schema collection"},
        path_{std::move(path)}, uri_{std::move(uri)},
        target_{std::move(target)} {
  }

  [[nodiscard]] auto path() const noexcept -> const std::filesystem::path & {
    return this->path_;
  }

  [[nodiscard]] auto uri() const noexcept
      -> const sourcemeta::core::JSON::String & {
    return this->uri_;
  }

  [[nodiscard]] auto target() const noexcept -> const std::filesystem::path & {
    return this->target_;
  }

private:
  std::filesystem::path path_;
  sourcemeta::core::JSON::String uri_;
  std::filesystem::path target_;
};

} // namespace sourcemeta::one

#endif
