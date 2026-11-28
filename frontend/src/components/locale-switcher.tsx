"use client";

import { useLocale, useTranslations } from "next-intl";

import { usePathname, useRouter } from "@/i18n/navigation";
import type { Locale } from "@/lib/catalog";
import { cn } from "@/lib/utils";

const options: Array<{ locale: Locale; short: string; name: string }> = [
  { locale: "bn", short: "বাং", name: "বাংলা" },
  { locale: "en", short: "EN", name: "English" },
];

export function LocaleSwitcher({ className }: { className?: string }) {
  const t = useTranslations("LocaleSwitcher");
  const locale = useLocale();
  const pathname = usePathname();
  const router = useRouter();

  function switchLocale(next: Locale) {
    if (next === locale) {
      return;
    }

    const search = window.location.search;
    const hash = window.location.hash;

    router.replace(`${pathname}${search}${hash}`, { locale: next });
  }

  return (
    <div
      role="group"
      aria-label={t("label")}
      className={cn(
        "flex items-center gap-0.5 rounded-full border border-border/80 bg-card/70 p-0.5 shadow-xs",
        className,
      )}
    >
      {options.map((option) => {
        const active = option.locale === locale;

        return (
          <button
            key={option.locale}
            type="button"
            onClick={() => switchLocale(option.locale)}
            aria-pressed={active}
            aria-label={option.name}
            title={option.name}
            className={cn(
              "rounded-full px-2 py-1 text-[10px] font-bold uppercase tracking-wider transition-colors",
              active
                ? "bg-forest text-cream shadow-sm"
                : "text-muted-foreground hover:bg-forest/5 hover:text-forest",
            )}
          >
            {option.short}
          </button>
        );
      })}
    </div>
  );
}
