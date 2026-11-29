import { ArrowRight, Compass, Home, Search } from "lucide-react";
import { getLocale, getTranslations } from "next-intl/server";

import { Button, buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export async function NotFoundView() {
  const t = await getTranslations("NotFound");
  const locale = await getLocale();

  return (
    <div
      className={cn(
        container,
        "relative isolate overflow-hidden py-16 sm:py-24",
      )}
    >
      <div
        aria-hidden
        className="pointer-events-none absolute left-1/2 top-6 -z-10 size-72 -translate-x-1/2 rounded-full bg-sand/60 blur-3xl"
      />

      <div className="mx-auto max-w-2xl text-center">
        <span className="ds-icon-tile mx-auto size-12">
          <Compass className="size-5" strokeWidth={1.7} />
        </span>

        <p
          aria-hidden
          className="mt-5 font-display text-[5rem] font-semibold leading-none tracking-[-0.04em] text-forest/10 sm:text-[6.5rem]"
        >
          404
        </p>
        <h1 className="-mt-3 ds-page-title">{t("title")}</h1>
        <p className="mx-auto mt-3 max-w-md ds-page-copy">{t("description")}</p>

        <form
          action={`/${locale}/shop`}
          method="GET"
          role="search"
          className="mx-auto mt-6 flex max-w-md items-center gap-1.5 rounded-full border border-border/80 bg-card p-1 pl-4 shadow-xs"
        >
          <Search className="size-4 shrink-0 text-muted-foreground" />
          <label htmlFor="not-found-search" className="sr-only">
            {t("searchLabel")}
          </label>
          <input
            id="not-found-search"
            name="q"
            type="search"
            placeholder={t("searchPlaceholder")}
            className="h-9 min-w-0 flex-1 bg-transparent text-[13px] text-foreground outline-none placeholder:text-muted-foreground/70"
          />
          <Button
            type="submit"
            className="h-9 rounded-full bg-forest px-4 text-[11px] font-semibold text-cream hover:bg-forest-deep"
          >
            {t("searchCta")}
          </Button>
        </form>

        <div className="mt-4 flex flex-wrap justify-center gap-2">
          <Link
            href="/shop"
            className={buttonVariants({
              className:
                "h-10 rounded-full bg-forest px-5 text-[11.5px] font-semibold text-cream hover:bg-forest-deep",
            })}
          >
            {t("cta")}
            <ArrowRight className="size-3.5" />
          </Link>
          <Link
            href="/"
            className={buttonVariants({
              variant: "outline",
              className:
                "h-10 rounded-full border-forest/20 px-5 text-[11.5px] font-semibold text-forest hover:bg-forest/5",
            })}
          >
            <Home className="size-3.5" />
            {t("home")}
          </Link>
        </div>

        <div className="mt-8 flex flex-wrap items-center justify-center gap-x-4 gap-y-2 text-[11px] font-medium text-forest/60">
          <Link href="/track-order" className="transition-colors hover:text-forest">
            {t("trackOrder")}
          </Link>
          <span aria-hidden className="size-1 rounded-full bg-border" />
          <Link
            href="/categories"
            className="transition-colors hover:text-forest"
          >
            {t("categories")}
          </Link>
          <span aria-hidden className="size-1 rounded-full bg-border" />
          <Link href="/contact" className="transition-colors hover:text-forest">
            {t("contact")}
          </Link>
        </div>
      </div>
    </div>
  );
}
