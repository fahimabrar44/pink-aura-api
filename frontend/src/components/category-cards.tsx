import {
  ArrowUpRight,
  Droplets,
  FlaskConical,
  Flower2,
  HeartPulse,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { Link } from "@/i18n/navigation";
import { countByCategory, type Category, type Locale } from "@/lib/catalog";
import { cn } from "@/lib/utils";

const iconMap = {
  supplements: FlaskConical,
  skincare: Droplets,
  haircare: Flower2,
  wellness: HeartPulse,
} as const;

export { iconMap as categoryIconMap };

export function CategoryCards({
  className,
  categories: items,
}: {
  className?: string;
  categories: Category[];
}) {
  const t = useTranslations("Categories");
  const locale = useLocale() as Locale;

  return (
    <div
      className={cn(
        "grid grid-cols-2 gap-3 md:grid-cols-4 md:gap-4",
        className,
      )}
    >
      {items.map((category, index) => {
        const Icon = iconMap[category.icon] ?? iconMap.wellness;
        const count = category.productCount ?? countByCategory(category.slug);

        return (
          <Link
            key={category.slug}
            href={`/categories/${category.slug}`}
            className={cn(
              "group relative flex min-h-[182px] flex-col overflow-hidden rounded-[1.4rem] border border-white/60 bg-gradient-to-br p-4 shadow-xs transition-all duration-300 hover:-translate-y-1 hover:shadow-[0_18px_40px_-24px_rgba(85,24,42,0.3)] md:min-h-[214px] md:p-5",
              category.gradient,
            )}
          >
            <div className="pointer-events-none absolute inset-0 bg-[radial-gradient(120%_90%_at_15%_0%,rgba(255,255,255,0.18),transparent_60%)]" />
            <Icon
              aria-hidden="true"
              className="pointer-events-none absolute -bottom-7 -right-6 size-32 text-forest/10 md:size-40"
              strokeWidth={1}
            />

            <div className="relative flex items-start justify-between gap-2">
              <span className="flex size-10 items-center justify-center rounded-full bg-white/65 text-forest shadow-xs ring-1 ring-white/70 backdrop-blur-sm">
                <Icon className="size-[18px]" strokeWidth={1.6} />
              </span>
              <span className="font-display text-xl font-semibold leading-none text-forest/25 md:text-2xl">
                {String(index + 1).padStart(2, "0")}
              </span>
            </div>

            <div className="relative mt-auto pt-10">
              <h3 className="font-display text-[1.15rem] font-semibold leading-tight text-forest-deep md:text-xl">
                {category.name[locale]}
              </h3>
              <p className="mt-1 line-clamp-2 text-[10.5px] leading-4 text-forest/60 md:text-[11.5px] md:leading-5">
                {category.description[locale]}
              </p>

              <div className="mt-3 flex items-center justify-between border-t border-forest/10 pt-2.5">
                <span className="text-[8.5px] font-bold uppercase tracking-[0.12em] text-forest/45 md:text-[9px]">
                  {t("productCount", { count })}
                </span>
                <span className="flex size-7 items-center justify-center rounded-full bg-forest text-cream transition-transform duration-300 group-hover:rotate-45">
                  <ArrowUpRight className="size-3.5" strokeWidth={2} />
                </span>
              </div>
            </div>
          </Link>
        );
      })}
    </div>
  );
}
