import { notFound } from "next/navigation";

/**
 * Catch-all for unknown paths inside a locale so the branded
 * `[locale]/not-found.tsx` (with header and footer) is used
 * instead of Next's built-in 404 screen.
 */
export default function CatchAllPage() {
  notFound();
}
