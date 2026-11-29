"use client";

import { ArrowRight, X } from "lucide-react";
import { useLocale } from "next-intl";
import { useState } from "react";

import { Link, usePathname } from "@/i18n/navigation";
import type { AdminBanner } from "@/lib/api";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const themeClasses: Record<string, string> = {
  forest: "bg-forest text-cream border-forest",
  clay: "bg-clay text-cream border-clay",
  gold: "bg-gold text-forest-deep border-gold",
  sky: "bg-sky-700 text-cream border-sky-700",
  cream: "bg-cream text-forest-deep border-cream",
};

function pagePlacement(pathname: string): string[] | null {
  if (pathname.startsWith("/admin")) return null;
  if (pathname === "/") return ["home", "all"];
  if (pathname.startsWith("/product")) return ["product", "shop", "all"];
  if (pathname.startsWith("/shop")) return ["shop", "all"];
  if (pathname.startsWith("/categories")) return ["category", "shop", "all"];
  if (pathname.startsWith("/cart")) return ["cart", "all"];
  if (pathname.startsWith("/checkout")) return ["checkout", "all"];
  if (pathname.startsWith("/account") || pathname.startsWith("/auth"))
    return ["account", "all"];
  return ["all"];
}

export function SiteOffers({ banners }: { banners: AdminBanner[] }) {
  const pathname = usePathname();
  const locale = useLocale();
  const [dismissed, setDismissed] = useState<string[]>([]);
  const placements = pagePlacement(pathname);

  if (!placements) {
    return null;
  }

  const matching = banners
    .filter(
      (banner) =>
        !dismissed.includes(banner.id) &&
        placements.includes(banner.placement),
    )
    .slice(0, 2);

  if (matching.length === 0) {
    return null;
  }

  return (
    <div className="border-b border-border/60 bg-background/80">
      <div className={cn(container, "flex flex-col gap-2 py-2.5")}>
        {matching.map((banner) => (
          <div
            key={banner.id}
            className={cn(
              "flex flex-wrap items-center gap-2.5 rounded-xl border px-3 py-2 shadow-xs sm:flex-nowrap",
              themeClasses[banner.theme] ?? themeClasses.forest,
            )}
          >
            <span className="min-w-0 flex-1">
              <span className="block text-[11px] font-semibold leading-4">
                {banner.title}
              </span>
              {banner.subtitle ? (
                <span className="mt-0.5 block truncate text-[10px] leading-4 opacity-75">
                  {banner.subtitle}
                </span>
              ) : null}
            </span>
            {banner.link_url ? (
              banner.link_url.startsWith("http") ? (
                <a
                  href={banner.link_url}
                  target="_blank"
                  rel="noreferrer"
                  className="inline-flex h-7 shrink-0 items-center gap-1 rounded-full bg-black/10 px-2.5 text-[9.5px] font-bold uppercase tracking-[0.06em] transition-colors hover:bg-black/15"
                >
                  {banner.cta_label || (locale === "bn" ? "দেখুন" : "View")}
                  <ArrowRight className="size-3" />
                </a>
              ) : (
                <Link
                  href={banner.link_url === "/products" ? "/shop" : banner.link_url}
                  className="inline-flex h-7 shrink-0 items-center gap-1 rounded-full bg-black/10 px-2.5 text-[9.5px] font-bold uppercase tracking-[0.06em] transition-colors hover:bg-black/15"
                >
                  {banner.cta_label || (locale === "bn" ? "দেখুন" : "View")}
                  <ArrowRight className="size-3" />
                </Link>
              )
            ) : null}
            <button
              type="button"
              onClick={() =>
                setDismissed((current) => [...current, banner.id])
              }
              aria-label="Dismiss offer"
              className="flex size-6 shrink-0 items-center justify-center rounded-full bg-black/10 transition-colors hover:bg-black/20"
            >
              <X className="size-3" />
            </button>
          </div>
        ))}
      </div>
    </div>
  );
}
