import type { Locale } from "@/lib/catalog";
import type { LocalizedCopy } from "@/lib/api";

export function siteCopy(
  value: LocalizedCopy | undefined,
  locale: Locale,
  fallback: string,
): string {
  const candidate = value?.[locale]?.trim();
  return candidate ? candidate : fallback;
}
