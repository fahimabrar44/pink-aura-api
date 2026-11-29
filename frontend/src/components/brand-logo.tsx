import Image from "next/image";
import { useTranslations } from "next-intl";

import { Link } from "@/i18n/navigation";
import { cn } from "@/lib/utils";

/**
 * Brand mark uses the supplied artwork. The wordmark stays alongside it so
 * the name remains readable at small sizes.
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
        "relative flex size-11 shrink-0 items-center justify-center overflow-hidden rounded-full bg-cream p-0.5 ring-1 sm:size-12",
        inverted ? "ring-cream/25" : "ring-forest/10",
        className,
      )}
    >
      <Image
        src="/logo-mark.png"
        alt=""
        width={256}
        height={256}
        loading="eager"
        className="size-full object-contain"
      />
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
