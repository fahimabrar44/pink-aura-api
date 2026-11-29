import {
  ArrowRight,
  ShieldCheck,
  Star,
} from "lucide-react";
import { getLocale, getTranslations } from "next-intl/server";

import { HeroProductCarousel } from "@/components/home/hero-product-carousel";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import type { StorefrontHomeContent } from "@/lib/api";
import { getFeaturedProducts, type Locale } from "@/lib/catalog";
import { getStoreProducts } from "@/lib/catalog-api";
import { formatNumber, formatRating } from "@/lib/format";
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
  const products = await getStoreProducts({ featured: true, limit: 4 });
  const carouselProducts =
    products.length > 0 ? products : getFeaturedProducts(4);

  if (carouselProducts.length === 0) {
    return null;
  }

  const social = carouselProducts[0];
  const rating = formatRating(social.rating, locale);
  const reviewCount = formatNumber(social.reviewCount, locale);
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
          "grid gap-6 py-5 sm:py-7 md:grid-cols-[1.05fr_0.95fr] md:items-center md:gap-6 md:py-7 lg:gap-9 lg:py-8 xl:py-9",
        )}
      >
        <div className="max-w-xl">
          <p className="inline-flex items-center gap-2 rounded-full border border-forest/15 bg-card/75 px-3 py-1.5 text-[10px] font-semibold tracking-[0.04em] text-forest shadow-xs backdrop-blur sm:text-[11px]">
            <span className="size-1.5 shrink-0 rounded-full bg-clay" />
            {copy(content?.eyebrow, t("eyebrow"))}
          </p>

          <h1 className="mt-3 font-display text-[1.95rem] font-semibold leading-[1.18] tracking-[-0.015em] text-forest-deep sm:text-[2.4rem] md:text-[2rem] lg:text-[2.45rem] xl:text-[2.7rem]">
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

          <p className="mt-3.5 max-w-lg text-[13.5px] leading-6 text-muted-foreground sm:text-[14px] sm:leading-6">
            {copy(content?.description, t("description"))}
          </p>

          <div className="mt-4 flex flex-col gap-2 sm:flex-row sm:items-center">
            <Link
              href="/shop"
              className={buttonVariants({
                className:
                  "h-11 rounded-full bg-forest px-6 text-[13px] font-semibold text-cream shadow-lg shadow-forest/15 hover:bg-forest-deep sm:px-6",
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
                  "h-11 rounded-full border-forest/20 bg-card/60 px-6 text-[13px] font-semibold text-forest-deep hover:bg-forest/5",
              })}
            >
              {copy(content?.secondaryCta, t("secondaryCta"))}
            </Link>
          </div>

          <div className="mt-4 flex flex-wrap items-center gap-x-3 gap-y-2">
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

        <HeroProductCarousel products={carouselProducts} />
      </div>
    </section>
  );
}
