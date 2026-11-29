import {
  ArrowRight,
  ArrowUpRight,
  ShieldCheck,
  Sparkles,
  Star,
} from "lucide-react";
import { getLocale, getTranslations } from "next-intl/server";

import { ProductVisual } from "@/components/product-visual";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import type { StorefrontHomeContent } from "@/lib/api";
import { getFeaturedProducts, type Locale } from "@/lib/catalog";
import { getStoreProducts } from "@/lib/catalog-api";
import { formatNumber, formatPrice, formatRating } from "@/lib/format";
import { siteCopy } from "@/lib/site-copy";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export async function Hero({
  content,
}: {
  content?: StorefrontHomeContent["hero"];
}) {
  const t = await getTranslations("Hero");
  const trustT = await getTranslations("Trust");
  const locale = (await getLocale()) as Locale;
  const featured =
    (await getStoreProducts({ featured: true, limit: 1 }))[0] ??
    getFeaturedProducts(1)[0];

  if (!featured) {
    return null;
  }

  const rating = formatRating(featured.rating, locale);
  const reviewCount = formatNumber(featured.reviewCount, locale);
  const copy = (value: Parameters<typeof siteCopy>[0], fallback: string) =>
    siteCopy(value, locale, fallback);

  return (
    <section className="relative isolate overflow-hidden border-b border-border/60">
      <div className="absolute inset-0 -z-10 bg-gradient-to-b from-cream/70 via-background to-background" />
      <div className="pointer-events-none absolute -left-28 top-0 -z-10 size-72 rounded-full bg-gold/12 blur-3xl" />
      <div className="pointer-events-none absolute -right-24 top-16 -z-10 size-[26rem] rounded-full bg-forest/8 blur-3xl" />

      <div
        className={cn(
          container,
          "grid gap-10 py-8 sm:py-10 md:grid-cols-[1.05fr_0.95fr] md:items-center md:gap-8 md:py-11 lg:gap-14 lg:py-12 xl:py-14",
        )}
      >
        <div className="max-w-xl">
          <p className="inline-flex items-center gap-2 rounded-full border border-forest/15 bg-card/75 px-3 py-1.5 text-[10px] font-semibold tracking-[0.04em] text-forest shadow-xs backdrop-blur sm:text-[11px]">
            <span className="size-1.5 shrink-0 rounded-full bg-clay" />
            {copy(content?.eyebrow, t("eyebrow"))}
          </p>

          <h1 className="mt-4 font-display text-[2.15rem] font-semibold leading-[1.22] tracking-[-0.015em] text-forest-deep sm:text-[2.7rem] md:text-[2.15rem] lg:text-[2.75rem] xl:text-[3.1rem]">
            <span className="block">{copy(content?.titleLine1, t("titleLine1"))}</span>
            <span className="relative mt-1 inline-block text-clay">
              {copy(content?.titleLine2, t("titleLine2"))}
              <svg
                aria-hidden="true"
                viewBox="0 0 260 12"
                preserveAspectRatio="none"
                className="absolute -bottom-2 left-0 h-2.5 w-full text-gold/70"
              >
                <path
                  d="M4 8.5C50 4 96 3.5 140 6.5s72 3 116-1.5"
                  fill="none"
                  stroke="currentColor"
                  strokeLinecap="round"
                  strokeWidth="3"
                />
              </svg>
            </span>
          </h1>

          <p className="mt-5 max-w-lg text-[14px] leading-6 text-muted-foreground sm:text-[15px] sm:leading-7">
            {copy(content?.description, t("description"))}
          </p>

          <div className="mt-6 flex flex-col gap-2.5 sm:flex-row sm:items-center">
            <Link
              href="/shop"
              className={buttonVariants({
                className:
                  "h-11 rounded-full bg-forest px-6 text-[13px] font-semibold text-cream shadow-lg shadow-forest/15 hover:bg-forest-deep sm:h-12 sm:px-7",
              })}
            >
              {copy(content?.primaryCta, t("primaryCta"))}
              <ArrowRight className="size-4" strokeWidth={2} />
            </Link>
            <Link
              href="#why-cross-cart"
              className={buttonVariants({
                variant: "outline",
                className:
                  "h-11 rounded-full border-forest/20 bg-card/60 px-6 text-[13px] font-semibold text-forest-deep hover:bg-forest/5 sm:h-12",
              })}
            >
              {copy(content?.secondaryCta, t("secondaryCta"))}
            </Link>
          </div>

          <div className="mt-6 flex flex-wrap items-center gap-x-3 gap-y-2">
            <div className="flex items-center gap-0.5 text-gold">
              {Array.from({ length: 5 }).map((_, index) => (
                <Star key={index} className="size-3.5 fill-gold" />
              ))}
            </div>
            <p className="text-[11px] font-medium text-muted-foreground sm:text-xs">
              {t("socialProof", { rating, count: reviewCount })}
            </p>
            <span className="hidden h-3.5 w-px bg-border sm:block" />
            <p className="flex items-center gap-1.5 text-[11px] font-medium text-forest/65 sm:text-xs">
              <ShieldCheck className="size-3.5 text-forest" strokeWidth={1.8} />
              {trustT("items.cod.title")}
            </p>
          </div>
        </div>

        <div className="relative mx-auto w-full max-w-[22rem] pb-2 sm:max-w-[24rem] md:max-w-[21rem] md:pb-0 xl:max-w-[23rem]">
          <div className="absolute inset-x-5 top-7 -bottom-3 -z-10 rounded-[2.6rem] bg-forest/10" />

          <div className="relative overflow-hidden rounded-[2.2rem] bg-forest-deep p-3.5 shadow-[0_32px_70px_-40px_rgba(27,61,46,0.8)] sm:rounded-[2.4rem] sm:p-4">
            <div className="flex items-center justify-between gap-3 px-1 pb-2.5 text-[9px] font-semibold uppercase tracking-[0.16em] text-cream/60">
              <span className="flex min-w-0 items-center gap-1.5 truncate">
                <Sparkles className="size-3 shrink-0 text-gold" />
                {t("featuredLabel")}
              </span>
              <span className="flex shrink-0 items-center gap-1 text-gold">
                <Star className="size-3 fill-gold" />
                {rating}
              </span>
            </div>

            <Link
              href={`/product/${featured.slug}`}
              aria-label={featured.name[locale]}
              className="group relative block rounded-[1.65rem] bg-[#f1e7d3] p-2"
            >
              <ProductVisual
                kind={featured.kind}
                tone={featured.tone}
                label={featured.packLabel}
                className="aspect-square w-full rounded-[1.35rem] transition-transform duration-500 group-hover:scale-[1.015]"
              />
              <span className="pointer-events-none absolute left-4 top-4 inline-flex items-center gap-1 rounded-full bg-gold px-2.5 py-1 text-[8px] font-bold uppercase tracking-[0.1em] text-forest-deep shadow-sm sm:left-5 sm:top-5">
                <ShieldCheck className="size-3" strokeWidth={2} />
                {t("badgeAuthentic")}
              </span>
            </Link>

            <div className="flex items-end justify-between gap-4 px-1.5 pb-1 pt-4">
              <div className="min-w-0">
                <Link
                  href={`/product/${featured.slug}`}
                  className="block truncate font-display text-lg font-semibold leading-snug text-cream transition-colors hover:text-gold sm:text-xl"
                >
                  {featured.name[locale]}
                </Link>
                <p className="mt-1 text-[10px] text-cream/50">
                  {featured.size[locale]}
                </p>
              </div>
              <div className="shrink-0 text-right">
                <p className="text-base font-bold text-gold sm:text-lg">
                  {formatPrice(featured.price, locale)}
                </p>
                {featured.compareAtPrice ? (
                  <p className="text-[10px] text-cream/40 line-through">
                    {formatPrice(featured.compareAtPrice, locale)}
                  </p>
                ) : null}
              </div>
            </div>

            <Link
              href={`/product/${featured.slug}`}
              className="mt-3 flex h-10 items-center justify-center gap-1.5 rounded-full border border-cream/15 text-[10px] font-semibold uppercase tracking-[0.14em] text-cream/75 transition-colors hover:bg-cream hover:text-forest"
            >
              {t("featuredCta")}
              <ArrowUpRight className="size-3.5" strokeWidth={2} />
            </Link>
          </div>
        </div>
      </div>
    </section>
  );
}
