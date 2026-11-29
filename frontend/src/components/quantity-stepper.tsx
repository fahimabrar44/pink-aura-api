"use client";

import { Minus, Plus } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import type { Locale } from "@/lib/catalog";
import { formatNumber } from "@/lib/format";
import { cn } from "@/lib/utils";

export function QuantityStepper({
  value,
  onChange,
  min = 1,
  max = 20,
  compact = false,
  className,
}: {
  value: number;
  onChange: (next: number) => void;
  min?: number;
  max?: number;
  compact?: boolean;
  className?: string;
}) {
  const t = useTranslations("Quantity");
  const locale = useLocale();
  const buttonSize = compact ? "size-8 sm:size-7" : "size-10 sm:size-9";

  return (
    <div
      className={cn(
        "inline-flex items-center rounded-full border border-border/80 bg-card p-0.5",
        className,
      )}
    >
      <button
        type="button"
        onClick={() => onChange(value - 1)}
        disabled={value <= min}
        aria-label={t("decrease")}
        className={cn(
          "flex items-center justify-center rounded-full text-forest transition-colors hover:bg-forest/8 disabled:pointer-events-none disabled:opacity-35",
          buttonSize,
        )}
      >
        <Minus className={compact ? "size-3" : "size-3.5"} strokeWidth={2} />
      </button>
      <span
        aria-live="polite"
        className={cn(
          "text-center text-[13px] font-semibold tabular-nums text-forest-deep",
          compact ? "w-6" : "w-8",
        )}
      >
        {formatNumber(value, locale as Locale)}
      </span>
      <button
        type="button"
        onClick={() => onChange(value + 1)}
        disabled={value >= max}
        aria-label={t("increase")}
        className={cn(
          "flex items-center justify-center rounded-full text-forest transition-colors hover:bg-forest/8 disabled:pointer-events-none disabled:opacity-35",
          buttonSize,
        )}
      >
        <Plus className={compact ? "size-3" : "size-3.5"} strokeWidth={2} />
      </button>
    </div>
  );
}
