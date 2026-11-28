import { Banknote, RotateCcw, ShieldCheck, Truck } from "lucide-react";
import { useTranslations } from "next-intl";

import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const items = [
  { key: "authentic", icon: ShieldCheck },
  { key: "cod", icon: Banknote },
  { key: "delivery", icon: Truck },
  { key: "returns", icon: RotateCcw },
] as const;

export function TrustStrip() {
  const t = useTranslations("Trust");

  return (
    <section className="border-b border-border/60 bg-card/55">
      <div
        className={cn(
          container,
          "grid grid-cols-2 gap-x-4 gap-y-6 py-7 sm:gap-x-8 md:grid-cols-4 md:py-8",
        )}
      >
        {items.map((item) => (
          <div key={item.key} className="flex items-start gap-2.5 md:gap-3">
            <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest ring-1 ring-forest/10 md:size-10">
              <item.icon className="size-4 md:size-[18px]" strokeWidth={1.7} />
            </span>
            <div className="min-w-0">
              <p className="text-[12px] font-semibold leading-4 text-forest-deep md:text-[13px]">
                {t(`items.${item.key}.title`)}
              </p>
              <p className="mt-1 text-[10.5px] leading-4 text-muted-foreground md:text-[11px] md:leading-[1.15rem]">
                {t(`items.${item.key}.description`)}
              </p>
            </div>
          </div>
        ))}
      </div>
    </section>
  );
}
