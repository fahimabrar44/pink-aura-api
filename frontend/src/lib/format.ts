import type { Locale } from "./catalog";

export function formatNumber(value: number, locale: Locale): string {
  return new Intl.NumberFormat(locale === "bn" ? "bn-IN" : "en-IN", {
    maximumFractionDigits: 0,
  }).format(value);
}

export function formatPrice(paisa: number, locale: Locale): string {
  const rupees = paisa / 100;
  const hasPaisa = Math.abs(rupees - Math.round(rupees)) > 0.004;

  return `₹${new Intl.NumberFormat(locale === "bn" ? "bn-IN" : "en-IN", {
    minimumFractionDigits: hasPaisa ? 2 : 0,
    maximumFractionDigits: hasPaisa ? 2 : 0,
  }).format(rupees)}`;
}

export function formatRating(value: number, locale: Locale): string {
  return new Intl.NumberFormat(locale === "bn" ? "bn-IN" : "en-IN", {
    minimumFractionDigits: 1,
    maximumFractionDigits: 1,
  }).format(value);
}

export function formatDate(value: string | Date, locale: Locale): string {
  const date = value instanceof Date ? value : new Date(value);

  if (Number.isNaN(date.getTime())) {
    return "—";
  }

  return new Intl.DateTimeFormat(locale === "bn" ? "bn-IN" : "en-IN", {
    day: "numeric",
    month: "short",
    year: "numeric",
  }).format(date);
}

export function formatDateTime(value: string | Date, locale: Locale): string {
  const date = value instanceof Date ? value : new Date(value);

  if (Number.isNaN(date.getTime())) {
    return "—";
  }

  return new Intl.DateTimeFormat(locale === "bn" ? "bn-IN" : "en-IN", {
    day: "numeric",
    month: "short",
    year: "numeric",
    hour: "2-digit",
    minute: "2-digit",
    hour12: false,
  }).format(date);
}

export function discountPercent(price: number, compareAtPrice?: number): number | null {
  if (!compareAtPrice || compareAtPrice <= price) {
    return null;
  }

  return Math.round(((compareAtPrice - price) / compareAtPrice) * 100);
}
