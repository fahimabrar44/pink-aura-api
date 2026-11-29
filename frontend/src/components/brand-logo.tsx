import { Sparkles } from "lucide-react";
import { useTranslations } from "next-intl";

import { Link } from "@/i18n/navigation";
import { cn } from "@/lib/utils";

/**
 * Temporary brand mark. The final logo art will replace the sparkle glyph,
 * so keep the surrounding wordmark and spacing intact.
 */
export function BrandMark({
  inverted = false,
  className,
}: {
  inverted?: boolean;
  className?: string;
}) {
  return (
    <span
      aria-hidden="true"
      className={cn(
        "relative flex size-10 shrink-0 items-center justify-center rounded-[0.9rem]",
        inverted ? "bg-cream text-forest" : "bg-forest text-cream",
        className,
      )}
    >
      <Sparkles className="size-[18px]" strokeWidth={1.7} />
      <span className="absolute right-1.5 top-1.5 size-1.5 rounded-full bg-gold" />
    </span>
  );
}

export function BrandLogo({
  inverted = false,
  className,
}: {
  inverted?: boolean;
  className?: string;
}) {
  const t = useTranslations("Header");

  return (
    <Link
      href="/"
      aria-label="Pink Aura Wellness"
      className={cn("group inline-flex items-center gap-3", className)}
    >
      <BrandMark
        inverted={inverted}
        className="transition-transform duration-300 group-hover:-rotate-3"
      />
      <span className="flex flex-col leading-none">
        <span
          className={cn(
            "font-display text-[1.4rem] font-semibold tracking-[-0.02em] sm:text-[1.5rem]",
            inverted ? "text-cream" : "text-forest-deep",
          )}
        >
          Pink Aura
        </span>
        <span
          className={cn(
            "mt-1.5 text-[8px] font-semibold uppercase tracking-[0.22em]",
            inverted ? "text-cream/55" : "text-forest/50",
          )}
        >
          {t("brandTagline")}
        </span>
      </span>
    </Link>
  );
}
