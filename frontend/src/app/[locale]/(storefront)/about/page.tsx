import {
  ArrowRight,
  FileText,
  HeartHandshake,
  ShieldCheck,
  Sparkles,
} from "lucide-react";
import type { Metadata } from "next";
import { getLocale, getTranslations } from "next-intl/server";

import { NewsletterSection } from "@/components/home/newsletter-section";
import { PageHero } from "@/components/page-hero";
import { ProductVisual } from "@/components/product-visual";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import { getProduct, type Locale } from "@/lib/catalog";
import { aboutContent } from "@/lib/site-content";
import { container } from "@/lib/styles";

const valueIcons = [ShieldCheck, FileText, HeartHandshake] as const;

export async function generateMetadata(): Promise<Metadata> {
  const locale = (await getLocale()) as Locale;

  return {
    title: aboutContent.title[locale],
    description: aboutContent.intro[locale],
  };
}

export default async function AboutPage() {
  const t = await getTranslations("AboutPage");
  const navT = await getTranslations("Nav");
  const locale = (await getLocale()) as Locale;
  const content = aboutContent;
  const supplement = getProduct("vitamin-d3-k2");
  const serum = getProduct("hyaluronic-glow-serum");

  return (
    <>
      <PageHero
        eyebrow={content.eyebrow[locale]}
        title={content.title[locale]}
        description={content.intro[locale]}
        crumbs={[
          { label: navT("home"), href: "/" },
          { label: navT("story") },
        ]}
      />

      <section className={container}>
        <div className="grid items-center gap-10 py-10 sm:py-14 md:grid-cols-2 md:gap-12 lg:gap-16">
          {supplement && serum ? (
            <div className="relative mx-auto w-full max-w-md">
              <div className="relative overflow-hidden rounded-[2.2rem] bg-[#fbe7ed] p-3.5 sm:p-4">
                <div className="grid grid-cols-[1.08fr_0.92fr] gap-3">
                  <ProductVisual
                    kind={supplement.kind}
                    tone={supplement.tone}
                    label={supplement.packLabel}
                    className="aspect-[3/4] rounded-[1.5rem]"
                  />
                  <div className="flex flex-col gap-3">
                    <div className="rounded-[1.5rem] bg-forest p-4 text-cream">
                      <Sparkles className="size-5 text-gold" strokeWidth={1.7} />
                      <p className="mt-3 font-display text-[1.05rem] font-semibold leading-tight">
                        {content.values[0].title[locale]}
                      </p>
                      <p className="mt-1 text-[9.5px] leading-4 text-cream/60">
                        {content.values[0].body[locale]}
                      </p>
                    </div>
                    <ProductVisual
                      kind={serum.kind}
                      tone={serum.tone}
                      label={serum.packLabel}
                      className="aspect-square w-full flex-1 rounded-[1.5rem]"
                    />
                  </div>
                </div>
              </div>
              <div className="absolute -bottom-4 left-5 flex items-center gap-2 rounded-2xl bg-gold px-4 py-3 text-forest-deep shadow-lg">
                <ShieldCheck className="size-4" strokeWidth={2} />
                <span className="text-[10px] font-bold uppercase tracking-[0.12em]">
                  {content.stats[0].value[locale]} {content.stats[0].label[locale]}
                </span>
              </div>
            </div>
          ) : null}

          <div>
            <h2 className="font-display text-[1.8rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.1rem]">
              {content.storyHeading[locale]}
            </h2>
            <div className="mt-4 space-y-3.5 text-[13px] leading-6 text-muted-foreground sm:text-sm sm:leading-7">
              {content.paragraphs.map((paragraph) => (
                <p key={paragraph.bn}>{paragraph[locale]}</p>
              ))}
            </div>

            <div className="mt-7 flex flex-col gap-2.5 sm:flex-row">
              <Link
                href="/shop"
                className={buttonVariants({
                  className:
                    "h-11 rounded-full bg-forest px-6 text-[13px] font-semibold text-cream hover:bg-forest-deep",
                })}
              >
                {t("shopCta")}
                <ArrowRight className="size-4" />
              </Link>
              <Link
                href="/contact"
                className={buttonVariants({
                  variant: "outline",
                  className:
                    "h-11 rounded-full border-forest/20 bg-card/60 px-6 text-[13px] font-semibold text-forest-deep hover:bg-forest/5",
                })}
              >
                {t("contactCta")}
              </Link>
            </div>
          </div>
        </div>
      </section>

      <section className="border-y border-border/60 bg-forest-deep text-cream">
        <div className={container}>
          <div className="grid divide-y divide-cream/10 py-2 sm:grid-cols-3 sm:divide-x sm:divide-y-0 sm:py-0">
            {content.stats.map((stat) => (
              <div key={stat.label.bn} className="px-2 py-6 text-center sm:px-6 sm:py-9">
                <p className="font-display text-[1.9rem] font-semibold leading-none text-gold sm:text-3xl">
                  {stat.value[locale]}
                </p>
                <p className="mt-2 text-[10px] font-bold uppercase tracking-[0.16em] text-cream/50">
                  {stat.label[locale]}
                </p>
              </div>
            ))}
          </div>
        </div>
      </section>

      <section className={container}>
        <div className="py-12 sm:py-16">
          <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay sm:text-[10px]">
            <span className="h-px w-5 bg-clay/60" />
            {t("valuesEyebrow")}
          </p>
          <h2 className="mt-2.5 max-w-lg font-display text-[1.8rem] font-semibold leading-tight text-forest-deep sm:text-[2.15rem]">
            {t("valuesTitle")}
          </h2>

          <div className="mt-7 grid gap-3 md:grid-cols-3 md:gap-4">
            {content.values.map((value, index) => {
              const Icon = valueIcons[index] ?? ShieldCheck;

              return (
                <div
                  key={value.title.bn}
                  className="rounded-[1.6rem] border border-border/60 bg-card p-5 shadow-xs sm:p-6"
                >
                  <span className="flex size-10 items-center justify-center rounded-full bg-forest/8 text-forest ring-1 ring-forest/10">
                    <Icon className="size-[18px]" strokeWidth={1.7} />
                  </span>
                  <h3 className="mt-4 font-display text-lg font-semibold text-forest-deep">
                    {value.title[locale]}
                  </h3>
                  <p className="mt-1.5 text-[12px] leading-5 text-muted-foreground">
                    {value.body[locale]}
                  </p>
                </div>
              );
            })}
          </div>
        </div>
      </section>

      <section className={container}>
        <div className="mb-12 overflow-hidden rounded-[2rem] bg-[#fbe7ed] px-6 py-9 sm:mb-16 sm:px-10 sm:py-11">
          <div className="mx-auto max-w-2xl text-center">
            <p className="text-[9px] font-bold uppercase tracking-[0.2em] text-clay">
              {t("closingEyebrow")}
            </p>
            <h2 className="mt-2 font-display text-[1.75rem] font-semibold leading-tight text-forest-deep sm:text-[2.1rem]">
              {t("closingTitle")}
            </h2>
            <p className="mx-auto mt-2.5 max-w-lg text-[13px] leading-6 text-forest/60">
              {content.closing[locale]}
            </p>
            <Link
              href="/shop"
              className={buttonVariants({
                className:
                  "mt-5 h-11 rounded-full bg-forest px-6 text-[13px] font-semibold text-cream hover:bg-forest-deep",
              })}
            >
              {t("shopCta")}
              <ArrowRight className="size-4" />
            </Link>
          </div>
        </div>
      </section>

      <NewsletterSection />
    </>
  );
}
