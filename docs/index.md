---
title: Home
hide:
  - navigation
---

# Welcome to Sourcemeta One

A high-performance, self-hosted [JSON Schema](https://json-schema.org)
micro-service that transforms your **existing Git repositories of schemas**
into the source of truth of your organisation: searchable, discoverable schema
catalogs with enterprise-grade governance capabilities.

<img alt="A screenshot of Sourcemeta One" loading="lazy" src="screenshot.webp" id="screenshot">

!!! info "About Us"

    [Sourcemeta](https://www.sourcemeta.com) is led by a member of the JSON
    Schema Technical Steering Committee. We are consultants, O'Reilly book
    authors, award-winning researchers, and open-source maintainers in the JSON
    Schema ecosystem.  *With us, you get unmatched specification compliance and
    battle-tested expertise that you simply won't find elsewhere.*

    Some of our other projects include
    **[Blaze](https://github.com/sourcemeta/blaze)** (ultra high-performance
    JSON Schema compiler), **[JSON Schema
    CLI](https://github.com/sourcemeta/jsonschema)** (the most comprehensive
    JSON Schema command-line tool), and
    **[LearnJSONSchema.com](https://www.learnjsonschema.com)** (the most
    popular JSON Schema reference documentation site).

Check out a live public example instance of Sourcemeta One at
[schemas.sourcemeta.com](https://schemas.sourcemeta.com).

!!! tip "New to schema-first API governance?"

    To get the most value out of Sourcemeta One, read our
    [guide](guide/index.md) first. It explains why the schema layer matters,
    how existing API tooling leaves it ungoverned, and how to adopt
    schema-first governance incrementally across your organisation.

## Use Cases

**Schema Catalog**: Most organisations have JSON Schemas scattered across Git
repositories with broken frontends, duct-tape integrations, or no
discoverability at all. Sourcemeta One sits on top of your existing
repositories and transforms them into a unified, searchable catalog where teams
can discover, browse, consume, and understand your data contracts.

**API Governance**: Establish organisation-wide standards for API design by
centralizing schema management, easily consuming external JSON Schema data
models, tracking schema quality, and ensuring consistency across teams and
services. Our [guide](guide/index.md) walks through the approach end-to-end.

**Tooling Infrastructure**: API and schema tooling companies can embed
Sourcemeta One as a foundational component in their own products. For example,
OpenAPI editors and developer platforms can leverage Sourcemeta's advanced
schema technology through the [HTTP API](api.md) to power their schema-related
features (such as offering built-in schema collections to their end users)
without building complex JSON Schema infrastructure from scratch. Embedding
Sourcemeta One in a product or service you provide to third parties for a fee or
other consideration, and offering it to third parties as a hosted or managed
service whether or not for a fee, each require a
[commercial license](commercial.md).

## Key Features

<div class="grid cards" markdown>

- :material-git: __GitOps-Native__ [Easy setup](configuration.md) from your
  existing Git repositories.  Governance-friendly by design—all schema changes
  go through Git approval workflows
- :material-language-html5: __Web Explorer__ Search and browse schemas across
  your organisation from an intuitive web interface. Disable for headless
  API-only deployments
- :material-code-braces: __Editor Integration__ Edit schemas in your IDE with
  full autocomplete support. Automatically accommodates Visual Studio Code
  [quirks](https://github.com/microsoft/vscode-json-languageservice/issues/224)
  like [broken auto-completion of
  meta-schemas](https://github.com/microsoft/vscode-json-languageservice/issues/149)
- :material-check: __Schema Health Checks__ Monitor and guarantee schema best
  practices with comprehensive built-in linting and [custom
  rules](configuration.md#linter) ([Enterprise](commercial.md)). The most
  advanced JSON Schema linter available, designed with input from the JSON
  Schema organisation
- :material-api: __Rich HTTP API__ High-performance programmatic access for
  CI/CD pipelines, tooling integration, and custom workflows. Check out the
  [documentation](api.md) to learn more
- :octicons-versions-16: __JSON Schema Compatibility__ Full support for JSON
  Schema Draft 3, Draft 4, Draft 6, Draft 7, 2019-09, and 2020-12, the [OpenAPI
  3.0](https://spec.openapis.org/oas/v3.0.4.html#schema-object), [OpenAPI
  3.1](https://spec.openapis.org/oas/v3.1.0.html#schema-object) and [OpenAPI
  3.2](https://spec.openapis.org/oas/v3.2.0.html#schema-object) Schema Object
  dialects, plus `format` validation, custom meta-schemas, [Standard Output
  Formats](https://json-schema.org/draft/2020-12/json-schema-core#name-output-formatting),
  annotation collection, JSON Schema
  [Bundling](https://json-schema.org/blog/posts/bundling-json-schema-compound-documents),
  and more
- :material-rocket: __High Performance__ Written in C++, delivering exceptional
  performance with minimal compute resources. Run instances on modest hardware,
  reducing infrastructure costs while maintaining enterprise-scale throughput
  with a stateless horizontally-scalable design
- :material-robot: __MCP Server (Enterprise)__ Every instance doubles as a
  fully-featured [Model Context Protocol](api.md#model-context-protocol)
  server, letting AI tooling discover schemas as resources and call every HTTP
  API action as a JSON-RPC tool
- :material-graph: __Linked Data Bridge (Enterprise)__ Promote validated
  JSON instances to [JSON-LD/RDF](api.md#rdf) using annotations on the very
  schemas that validate them, turning the catalog into a [bridge between your
  JSON data and knowledge
  graphs](https://www.sourcemeta.com/blog/json-schema-jsonld-interoperability/)
- :material-update: __Dialect Upgrades (Enterprise)__ Serve a schema that
  declares an official dialect [upgraded](api.md#fetch) to a newer JSON Schema
  dialect on request, so consumers get the dialect their tooling understands
  without anybody maintaining converted copies in Git, [solving dialect
  fragmentation with
  auto-upgrades](https://www.sourcemeta.com/blog/json-schema-dialect-auto-upgrade/)
- :material-lock: __Access Control (Enterprise)__ Gate part of your catalog, or
  the entire instance, behind [authentication](configuration.md#authentication)
  policies, keeping schemas private to the consumers you choose

</div>

## Stateless by Design

Sourcemeta One has no database, no write path, and no stateful persistence. It
deploys out of a Git repository that represents the source of truth in your
organisation. This is not a missing feature. It is the core architectural
decision that makes everything else stronger.

This means that the only way to change what the registry serves is to change
what is in Git, which means going through a pull request: proposable,
reviewable, reversible, and audited by default. This is a direct application of
[GitOps](https://opengitops.dev/), where governance is not a policy people
follow but a structural property of the system.

In comparison, stateful registries that accept writes directly over their API
must bolt approval workflows on top, rebuilding what Git already provides
natively. By removing the write path entirely, every schema change
automatically flows through the same review process, branch protection rules,
and CI checks your engineers already use for code. No additional plugin system
required.

For a deeper look at this approach and how it applies to schema-first API
governance, see our [guide](guide/approach.md).

## Enterprise Ready

**Zero-dependency deployment**: Maintain complete control over your schema data
with straightforward deployment without any additional runtime dependency such
as databases. Perfect for highly-regulated industries, compliance requirements,
and airgapped environments where every dependency creates security and
operational risk.

**Source-available**: Sourcemeta One is publicly available on
[GitHub](https://github.com/sourcemeta/one), providing complete code
transparency for security audits, compliance reviews, internal assessments, and
modification. Enterprises can examine every line of code, eliminating black-box
concerns and ensuring no vendor lock-in.

**Supply chain security**: The Enterprise container image is cryptographically
signed with Cosign/Sigstore, includes a signed SPDX Software Bill of Materials
(SBOM), publishes a [SLSA](https://slsa.dev/spec/v1.0/) Build Level 3
Provenance attestation, and ships with the OpenSSL FIPS provider for FIPS-ready
cryptography. See the [commercial documentation](./commercial.md#supply-chain-security)
for details.

**Expert commercial support & training**: [Commercial
Licenses](./commercial.md) give you access to world-class JSON Schema expertise
whenever you need it. Upon request, we provide managed hosting, and we also
offer advanced tailored consultancy and training programs to elevate your
team's schema design capabilities. [Reach out](mailto:hello@sourcemeta.com) to
discuss further!

## Roadmap

As an early-stage bootstrapped startup, we're rapidly implementing new
capabilities, but the current Sourcemeta One represents just the beginning of
our vision. Your feedback is crucial in helping us build the schema management
solution the industry needs.

- **Automatic schema downgrades**: Seamlessly serve your schemas in older JSON
  Schema versions that external tools require, complementing the [dialect
  upgrades](commercial.md#dialect-upgrades) available today
- **Schema evolution and transforms**: Convert data between schema versions and
  formats. Includes schema evolution (i.e. v1 to v2) to arbitrary data
  transformations (i.e. Celsius to Fahrenheit)
- **Step-through Online Schema Debugger**: Visual schema evaluation debugger
  that highlights validation logic line-by-line in both schema and instance
  data for faster troubleshooting
- **Documentation Generation**: Human-readable schema documentation that
  business teams and non-technical stakeholders can easily understand
- **More Specification Support**: Native ingestion of AsyncAPI, SDF, W3C Web of
  Things, and other specifications that embed JSON Schema, with the full
  benefits of Sourcemeta One. OpenAPI descriptions are served today
- **Gateway Functionality**: Structured Output LLM negotiation, API
  specification testing proxy, data ingestion endpoints, and other advanced
  validation gateway capabilities (such as dynamically testing strictness of
  schemas against runtime data)

Do you have other needs? Don't hesitate in [writing to
us](mailto:hello@sourcemeta.com) any time. We are friendly!

## Next Steps

Ready to transform your scattered schemas into a powerful discovery platform?
Head over to the [Getting Started](getting-started.md) guide and get up and
running in minutes.

Prefer to understand the *why* before the *how*? Our [guide to schema-first
API governance](guide/index.md) walks through the problem, the mental model,
and how to incrementally adopt it across an existing API landscape.
