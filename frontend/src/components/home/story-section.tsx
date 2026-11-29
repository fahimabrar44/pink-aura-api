import {
  ArrowRight,
  BadgeCheck,
  FileText,
  ShieldCheck,
  Wallet,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { ProductVisual } from "@/components/product-visual";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import type { StorefrontHomeContent } from "@/lib/api";
import { getProduct, type Locale } from "@/lib/catalog";
import { formatNumber } from "@/lib/format";
import { siteCopy } from "@/lib/site-copy";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export function StorySection({
  content,
}: {
  content?: StorefrontHomeContent["story"];
}) {
  const t = useTranslations("Story");
  const trustT = useTranslations("Trust");
  const locale = useLocale() as Locale;
  const supplement = getProduct("vitamin-d3-k2");
  const serum = getProduct("hyaluronic-glow-serum");
  const copy = (value: Parameters<typeof siteCopy>[0], fallback: string) =>
    siteCopy(value, locale, fallback);

  if (!supplement || !serum) {
    return null;
  }

  const points = [
    {
      icon: BadgeCheck,
      title: t("points.quality.title"),
      description: t("points.quality.description"),
    },
    {
      icon: FileText,
      title: t("points.transparency.title"),
      description: t("points.transparency.description"),
    },
    {
      icon: Wallet,
      title: t("points.convenience.title"),
      description: t("points.convenience.description"),
    },
  ];

  return (
    <section
      id="why-cross-cart"
      className="scroll-mt-24 border-b border-border/60 bg-card/50 py-14 sm:py-18 lg:py-24"
    >
      <div
        className={cn(
          container,
          "grid items-center gap-12 md:grid-cols-2 md:gap-10 lg:gap-16",
        )}
      >
        <div className="relative order-2 mx-auto w-full max-w-md pb-6 md:order-1 md:max-w-none md:pb-0">
          <div className="relative overflow-hidden rounded-[2rem] bg-[#f2e9d8] p-3 sm:p-4">
            <div className="pointer-events-none absolute -right-14 -top-14 size-48 rounded-full bg-white/50 blur-2xl" />
            <div className="relative grid grid-cols-[1.08fr_0.92fr] gap-3">
              <ProductVisual
                kind={supplement.kind}
                tone={supplement.tone}
                label={supplement.packLabel}
                className="aspect-[3/4] rounded-[1.45rem]"
              />

              <div className="flex flex-col gap-3">
                <div className="rounded-[1.45rem] bg-forest p-4 text-cream shadow-sm">
                  <ShieldCheck className="size-5 text-gold" strokeWidth={1.7} />
                  <p className="mt-3 font-display text-[1.05rem] font-semibold leading-tight">
                    {trustT("items.authentic.title")}
                  </p>
                  <p className="mt-1 text-[9.5px] leading-4 text-cream/60">
                    {trustT("items.authentic.description")}
                  </p>
                </div>

                <ProductVisual
                  kind={serum.kind}
                  tone={serum.tone}
                  label={serum.packLabel}
                  className="aspect-square w-full flex-1 rounded-[1.45rem]"
                />
              </div>
            </div>
          </div>

          <div className="absolute -bottom-1 left-4 flex items-center gap-3 rounded-2xl bg-gold px-4 py-3 shadow-[0_16px_40px_-18px_rgba(27,61,46,0.45)] sm:left-7">
            <span className="font-display text-2xl font-semibold leading-none text-forest-deep">
              {formatNumber(7, locale)}
            </span>
            <span className="max-w-24 text-[9px] font-bold uppercase leading-3.5 tracking-[0.1em] text-forest-deep/70">
              {trustT("items.returns.title")}
            </span>
          </div>
        </div>

        <div className="order-1 md:order-2">
          <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay sm:text-[10px]">
            <span className="h-px w-5 bg-clay/60" />
            {copy(content?.eyebrow, t("eyebrow"))}
          </p>
          <h2 className="mt-2.5 max-w-lg font-display text-[1.8rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.15rem] lg:text-[2.5rem]">
            {copy(content?.title, t("title"))}
          </h2>
          <p className="mt-3 max-w-xl text-[13px] leading-6 text-muted-foreground sm:text-sm sm:leading-7">
            {copy(content?.description, t("description"))}
          </p>

          <ul className="mt-6 space-y-4 sm:mt-7">
            {points.map((point) => (
              <li key={point.title} className="flex gap-3">
                <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest ring-1 ring-forest/10">
                  <point.icon className="size-4" strokeWidth={1.8} />
                </span>
                <div>
                  <p className="text-[13px] font-semibold text-forest-deep">
                    {point.title}
                  </p>
                  <p className="mt-0.5 text-[11.5px] leading-5 text-muted-foreground">
                    {point.description}
                  </p>
                </div>
              </li>
            ))}
          </ul>

          <Link
            href="/shop"
            className={buttonVariants({
              className:
                "mt-7 h-11 rounded-full bg-forest px-6 text-[13px] font-semibold text-cream hover:bg-forest-deep",
            })}
          >
            {copy(content?.cta, t("cta"))}
            <ArrowRight className="size-4" strokeWidth={2} />
          </Link>
        </div>
      </div>
    </section>
  );
}
