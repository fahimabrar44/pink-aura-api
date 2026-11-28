import { BadgeCheck, MapPin, Quote, Star } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { SectionHeading } from "@/components/section-heading";
import type { Locale } from "@/lib/catalog";
import { formatRating } from "@/lib/format";
import { container } from "@/lib/styles";

export function Testimonials() {
  const t = useTranslations("Testimonials");
  const locale = useLocale() as Locale;

  const items = [
    {
      quote: t("items.one.quote"),
      name: t("items.one.name"),
      location: t("items.one.location"),
    },
    {
      quote: t("items.two.quote"),
      name: t("items.two.name"),
      location: t("items.two.location"),
    },
    {
      quote: t("items.three.quote"),
      name: t("items.three.name"),
      location: t("items.three.location"),
    },
  ];

  return (
    <section className="py-14 sm:py-18 lg:py-20">
      <div className={container}>
        <SectionHeading
          eyebrow={t("eyebrow")}
          title={t("title")}
          action={
            <div className="flex items-center gap-3 rounded-2xl border border-border/70 bg-card px-4 py-2.5 shadow-xs">
              <span className="font-display text-2xl font-semibold leading-none text-forest">
                {formatRating(4.9, locale)}
              </span>
              <div>
                <div className="flex items-center gap-0.5 text-gold">
                  {Array.from({ length: 5 }).map((_, index) => (
                    <Star key={index} className="size-3 fill-gold" />
                  ))}
                </div>
                <p className="mt-0.5 text-[9.5px] font-medium text-muted-foreground">
                  {t("summaryCount")}
                </p>
              </div>
            </div>
          }
        />

        <div className="mt-8 grid gap-3 md:grid-cols-3 md:gap-4">
          {items.map((item) => {
            const initial = item.name.trim().charAt(0);

            return (
              <figure
                key={item.name}
                className="relative flex h-full flex-col rounded-[1.5rem] border border-border/60 bg-card p-5 shadow-xs sm:p-6"
              >
                <Quote
                  aria-hidden="true"
                  className="absolute right-5 top-5 size-7 text-forest/10"
                  strokeWidth={1.2}
                />

                <div className="flex items-center gap-0.5 text-gold">
                  {Array.from({ length: 5 }).map((_, index) => (
                    <Star key={index} className="size-3.5 fill-gold" />
                  ))}
                </div>

                <blockquote className="mt-3.5 flex-1 text-[12.5px] leading-6 text-foreground/80">
                  “{item.quote}”
                </blockquote>

                <figcaption className="mt-5 flex items-center gap-3 border-t border-border/60 pt-4">
                  <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest/10 font-display text-sm font-semibold text-forest">
                    {initial}
                  </span>
                  <div className="min-w-0 flex-1">
                    <p className="truncate text-[12.5px] font-semibold text-forest-deep">
                      {item.name}
                    </p>
                    <p className="mt-0.5 flex items-center gap-1 text-[10px] text-muted-foreground">
                      <MapPin className="size-2.5" />
                      {item.location}
                    </p>
                  </div>
                  <span className="flex shrink-0 items-center gap-1 rounded-full bg-forest/6 px-2 py-0.5 text-[8.5px] font-semibold text-forest/65">
                    <BadgeCheck className="size-3" strokeWidth={2} />
                    {t("verified")}
                  </span>
                </figcaption>
              </figure>
            );
          })}
        </div>
      </div>
    </section>
  );
}
