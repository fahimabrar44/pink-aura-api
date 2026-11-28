import {
  ArrowUpRight,
  Droplets,
  FlaskConical,
  Flower2,
  HeartPulse,
} from "lucide-react";
import { useTranslations } from "next-intl";

import { Link } from "@/i18n/navigation";
import { categories, countByCategory } from "@/lib/catalog";
import { cn } from "@/lib/utils";

const iconMap = {
  supplements: FlaskConical,
  skincare: Droplets,
  haircare: Flower2,
  wellness: HeartPulse,
} as const;

export { iconMap as categoryIconMap };

export function CategoryCards({ className }: { className?: string }) {
  const t = useTranslations("Categories");

  return (
    <div
      className={cn(
        "grid grid-cols-2 gap-3 md:grid-cols-4 md:gap-4",
        className,
      )}
    >
      {categories.map((category, index) => {
        const Icon = iconMap[category.icon];
        const count = countByCategory(category.slug);

        return (
          <Link
            key={category.slug}
            href={`/categories/${category.slug}`}
            className={cn(
              "group relative flex min-h-[182px] flex-col overflow-hidden rounded-[1.4rem] border border-white/60 bg-gradient-to-br p-4 shadow-xs transition-all duration-300 hover:-translate-y-1 hover:shadow-[0_18px_40px_-24px_rgba(27,61,46,0.3)] md:min-h-[214px] md:p-5",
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
                {t(`items.${category.slug}.name`)}
              </h3>
              <p className="mt-1 line-clamp-2 text-[10.5px] leading-4 text-forest/60 md:text-[11.5px] md:leading-5">
                {t(`items.${category.slug}.description`)}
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
