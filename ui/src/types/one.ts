// Shapes verified against a running Sourcemeta One instance's HTTP API.

export type DirectoryEntry =
  | {
      name: string;
      type: "directory";
      health: number;
      resources: { schema: number; openapi: number };
      path: string;
      title?: string;
      description?: string;
      email?: string;
      github?: string;
      website?: string;
      private: boolean;
    }
  | {
      name: string;
      type: "schema" | "openapi";
      path: string;
      identifier: string;
      bytes: number;
      bytesBundled: number;
      baseDialect: string;
      conformsTo: string;
      dialect: string;
      health: number;
      dependencies: number;
      priority: number;
      alert: string | null;
      private: boolean;
    };

export type DirectoryListing = {
  health: number;
  resources: { schema: number; openapi: number };
  entries: DirectoryEntry[];
  private: boolean;
  path: string;
  url: string;
  breadcrumb: { name: string; path: string }[];
};

export type SearchResult = {
  type: "schema" | "openapi";
  path: string;
  identifier: string;
  title: string;
  description: string;
  priority: number;
  health: number;
};

export type SchemaMetadata = {
  bytes: number;
  bytesBundled: number;
  identifier: string;
  path: string;
  type: "schema" | "openapi";
  baseDialect: string;
  conformsTo: string;
  dialect: string;
  health: number;
  priority: number;
  private: boolean;
  title?: string;
  description?: string;
  dependencies?: number;
  alert?: string | null;
  examples: unknown[];
  breadcrumb: { name: string; path: string }[];
};

export type EvaluationError = {
  keywordLocation: string;
  absoluteKeywordLocation: string;
  instanceLocation: string;
  error: string;
};

export type EvaluationResult = {
  valid: boolean;
  errors?: EvaluationError[];
};

export type TraceStepType = "push" | "pass" | "fail";

export type TraceStep = {
  type: TraceStepType;
  name: string;
  evaluatePath: string;
  instanceLocation: string;
  instancePositions: number[];
  keywordLocation: string;
  annotation: unknown;
  message: string | null;
  vocabulary: string | null;
};

export type TraceResult = {
  valid: boolean;
  steps: TraceStep[];
};

export type DependencyEdgeEnd = {
  identifier: string;
  type: "schema" | "openapi";
  baseDialect: string;
};

export type DependencyEdge = {
  from: DependencyEdgeEnd & { location: string };
  to: DependencyEdgeEnd;
};

export type LintFinding = {
  name: string;
  message: string;
  description: string | null;
  custom: boolean;
  pointers: string[];
};

export type HealthReport = {
  score: number;
  errors: LintFinding[];
};

export type SchemaPositions = Record<string, [number, number, number, number]>;

// Keyword occurrence counts, grouped by vocabulary URI then keyword name.
export type SchemaStats = Record<string, Record<string, number>>;

// An OpenAPI description reports where its Objects sit beside the schema
// locations inside them, and only the latter carry the schema fields.
export type SchemaLocationEntry = {
  parent: string | null;
  type: string;
  pointer: string;
  position: [number, number, number, number];
  defaultDialect?: string;
  root?: string | null;
  base?: string;
  relativePointer?: string;
  dialect?: string;
  baseDialect?: string;
  propertyName?: boolean;
  orphan?: boolean;
};

export type SchemaLocations = {
  static: Record<string, SchemaLocationEntry>;
  dynamic: Record<string, SchemaLocationEntry>;
};

export type ProblemDetails = {
  type: string;
  title: string;
  status: number;
  detail: string;
};
