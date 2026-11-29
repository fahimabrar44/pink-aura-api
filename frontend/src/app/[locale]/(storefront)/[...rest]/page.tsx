import { notFound } from "next/navigation";

/**
 * Catch-all for unknown paths inside a locale so the storefront
 * `not-found.tsx` (with header, footer and support widget) is used
 * instead of Next's built-in 404 screen.
 */
export default function CatchAllPage() {
  notFound();
}
