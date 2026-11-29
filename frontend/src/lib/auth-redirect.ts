/**
 * Resolves the path to open after sign-in. Only same-origin, locale-less app
 * paths are accepted so a crafted ?next= value cannot become an open redirect.
 */
export function postAuthPath(
  fallback = "/account",
  explicit?: string,
): string {
  let candidate = explicit;

  if (!candidate && typeof window !== "undefined") {
    candidate = new URLSearchParams(window.location.search).get("next") ?? undefined;
  }

  if (
    candidate &&
    candidate.startsWith("/") &&
    !candidate.startsWith("//") &&
    !candidate.startsWith("/api") &&
    !candidate.includes("://")
  ) {
    return candidate;
  }

  return fallback;
}
