import { Sparkles } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { NewsletterForm } from "@/components/newsletter-form";
import type { StorefrontHomeContent } from "@/lib/api";
import type { Locale } from "@/lib/catalog";
import { siteCopy } from "@/lib/site-copy";
import { container } from "@/lib/styles";

export function NewsletterSection({
  content,
}: {
  content?: StorefrontHomeContent["newsletter"];
}) {
  const t = useTranslations("Newsletter");
  const locale = useLocale() as Locale;
  const copy = (value: Parameters<typeof siteCopy>[0], fallback: string) =>
    siteCopy(value, locale, fallback);

  return (
    <section id="newsletter" className="scroll-mt-24 pb-14 sm:pb-18 lg:pb-20">
      <div className={container}>
        <div className="relative isolate overflow-hidden rounded-[2rem] bg-forest-deep px-5 py-9 sm:rounded-[2.5rem] sm:px-9 sm:py-12 lg:px-14 lg:py-14">
          <div className="pointer-events-none absolute -right-20 -top-24 -z-10 size-72 rounded-full bg-forest/70 blur-3xl" />
          <div className="pointer-events-none absolute -bottom-24 -left-16 -z-10 size-64 rounded-full bg-gold/10 blur-3xl" />
          <div
            aria-hidden
            className="pointer-events-none absolute right-8 top-1/2 hidden -translate-y-1/2 select-none font-display text-[10rem] leading-none text-cream/[0.035] lg:block"
          >
            PA
          </div>

          <div className="relative grid gap-7 md:grid-cols-[1.02fr_0.98fr] md:items-center md:gap-10">
            <div>
              <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-gold sm:text-[10px]">
                <Sparkles className="size-3.5" />
                {copy(content?.eyebrow, t("eyebrow"))}
              </p>
              <h2 className="mt-3 max-w-md font-display text-[1.75rem] font-semibold leading-tight tracking-[-0.01em] text-cream sm:text-[2.1rem]">
                {copy(content?.title, t("title"))}
              </h2>
              <p className="mt-2.5 max-w-md text-[12.5px] leading-[1.4rem] text-cream/60 sm:text-[13px] sm:leading-6">
                {copy(content?.description, t("description"))}
              </p>
            </div>

            <div className="w-full md:justify-self-end lg:max-w-md">
              <NewsletterForm />
            </div>
          </div>
        </div>
      </div>
    </section>
  );
}
