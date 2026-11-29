"use client";

import { ArrowRight, Menu, Search, ShoppingBag, UserRound, X } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useState } from "react";

import { BrandLogo } from "@/components/brand-logo";
import { useCart } from "@/components/cart/cart-store";
import { LocaleSwitcher } from "@/components/locale-switcher";
import { Link, usePathname } from "@/i18n/navigation";
import { useAuth } from "@/lib/auth-store";
import type { Category, Locale } from "@/lib/catalog";
import { formatNumber } from "@/lib/format";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const navItems = [
  { key: "home", href: "/" },
  { key: "shop", href: "/shop" },
  { key: "categories", href: "/categories" },
  { key: "story", href: "/about" },
  { key: "contact", href: "/contact" },
] as const;

export function SiteHeader({
  announcement,
  categories,
}: {
  announcement?: string;
  categories: Category[];
}) {
  const t = useTranslations("Header");
  const navT = useTranslations("Nav");
  const categoryT = useTranslations("Categories");
  const announcementT = useTranslations("Announcement");
  const locale = useLocale() as Locale;
  const pathname = usePathname();
  const { count, hydrated } = useCart();
  const { status, user } = useAuth();
  const [open, setOpen] = useState(false);

  const accountHref = status === "authenticated" ? "/account" : "/auth/login";

  useEffect(() => {
    if (!open) {
      return;
    }

    function onKeyDown(event: KeyboardEvent) {
      if (event.key === "Escape") {
        setOpen(false);
      }
    }

    document.addEventListener("keydown", onKeyDown);
    return () => document.removeEventListener("keydown", onKeyDown);
  }, [open]);

  function isActive(href: string) {
    if (href === "/") {
      return pathname === "/";
    }
    if (href === "/shop") {
      return pathname.startsWith("/shop") || pathname.startsWith("/product");
    }
    return pathname === href || pathname.startsWith(`${href}/`);
  }

  const cartLabel =
    hydrated && count > 0
      ? t("cartWithCount", { count })
      : t("cart");

  return (
    <>
      <div className="bg-forest-deep">
        <div
          className={cn(
            container,
            "flex h-8 items-center justify-center text-center",
          )}
        >
          <p className="truncate text-[10px] font-medium tracking-[0.02em] text-cream/80 sm:text-[11px]">
            {announcement?.trim() || announcementT("message")}
          </p>
        </div>
      </div>

      <header className="sticky top-0 z-50 border-b border-border/70 bg-background/92 backdrop-blur-xl supports-[backdrop-filter]:bg-background/85">
        <div
          className={cn(
            container,
            "flex h-[4.25rem] items-center gap-3 lg:h-[4.75rem]",
          )}
        >
          <BrandLogo className="shrink-0" />

          <nav
            aria-label={navT("home")}
            className="ml-2 hidden items-center gap-0.5 md:flex lg:ml-5"
          >
            {navItems.map((item) => (
              <Link
                key={item.key}
                href={item.href}
                aria-current={isActive(item.href) ? "page" : undefined}
                className={cn(
                  "relative rounded-full px-2.5 py-2 text-[12.5px] font-semibold transition-colors lg:px-3",
                  isActive(item.href)
                    ? "text-forest"
                    : "text-forest/60 hover:bg-forest/5 hover:text-forest",
                )}
              >
                {navT(item.key)}
                {isActive(item.href) ? (
                  <span className="absolute inset-x-2.5 -bottom-[0.3rem] h-[2px] rounded-full bg-clay lg:inset-x-3" />
                ) : null}
              </Link>
            ))}
          </nav>

          <form
            action={`/${locale}/shop`}
            method="GET"
            role="search"
            className="ml-auto hidden items-center gap-1.5 rounded-full border border-border/80 bg-card py-1 pl-3 pr-1 shadow-xs lg:flex"
          >
            <Search className="size-3.5 shrink-0 text-muted-foreground" />
            <label htmlFor="header-search" className="sr-only">
              {t("searchLabel")}
            </label>
            <input
              id="header-search"
              name="q"
              type="search"
              placeholder={t("searchPlaceholder")}
              className="h-7 w-28 min-w-0 bg-transparent text-xs text-foreground outline-none placeholder:text-muted-foreground/75 xl:w-40"
            />
            <button
              type="submit"
              aria-label={t("searchLabel")}
              className="flex size-7 shrink-0 items-center justify-center rounded-full bg-forest text-cream transition-colors hover:bg-forest-deep"
            >
              <ArrowRight className="size-3.5" strokeWidth={2} />
            </button>
          </form>

          <div className="ml-auto flex items-center gap-1.5 sm:gap-2 lg:ml-2">
            <Link
              href="/shop"
              aria-label={t("searchLabel")}
              className="hidden size-9 items-center justify-center rounded-full border border-border/80 bg-card text-forest shadow-xs transition-colors hover:border-forest hover:bg-forest hover:text-cream min-[900px]:flex lg:hidden"
            >
              <Search className="size-4" strokeWidth={1.8} />
            </Link>

            <LocaleSwitcher className="hidden sm:flex" />

            <Link
              href={accountHref}
              aria-label={
                status === "authenticated" && user
                  ? `${t("account")} — ${user.full_name}`
                  : t("loginCta")
              }
              className="relative hidden size-9 items-center justify-center rounded-full border border-border/80 bg-card text-forest shadow-xs transition-colors hover:border-forest hover:bg-forest hover:text-cream sm:flex"
            >
              <UserRound className="size-4" strokeWidth={1.8} />
              {status === "authenticated" ? (
                <span className="absolute right-1 top-1 size-1.5 rounded-full bg-clay ring-2 ring-card" />
              ) : null}
            </Link>

            <Link
              href="/cart"
              aria-label={cartLabel}
              className="relative flex size-9 items-center justify-center rounded-full border border-border/80 bg-card text-forest shadow-xs transition-colors hover:border-forest hover:bg-forest hover:text-cream"
            >
              <ShoppingBag className="size-4" strokeWidth={1.8} />
              {hydrated && count > 0 ? (
                <span className="absolute -right-1.5 -top-1.5 flex min-w-4 items-center justify-center rounded-full bg-clay px-1 text-[9px] font-bold leading-4 text-cream">
                  {formatNumber(count, locale as Locale)}
                </span>
              ) : null}
            </Link>

            <button
              type="button"
              onClick={() => setOpen((value) => !value)}
              aria-label={open ? t("closeMenu") : t("openMenu")}
              aria-expanded={open}
              aria-controls="mobile-menu"
              className="flex size-9 items-center justify-center rounded-full border border-border/80 bg-card text-forest shadow-xs transition-colors hover:border-forest hover:bg-forest hover:text-cream md:hidden"
            >
              {open ? (
                <X className="size-4" strokeWidth={2} />
              ) : (
                <Menu className="size-4" strokeWidth={2} />
              )}
            </button>
          </div>
        </div>

        {open ? (
          <div
            id="mobile-menu"
            className="absolute inset-x-0 top-full max-h-[calc(100dvh-4.25rem)] overflow-y-auto border-t border-border/70 bg-background shadow-2xl md:hidden"
          >
            <div className={cn(container, "space-y-5 py-5")}>
              <form
                action={`/${locale}/shop`}
                method="GET"
                role="search"
                className="flex items-center gap-2 rounded-full border border-border/80 bg-card py-1 pl-4 pr-1 shadow-xs"
              >
                <Search className="size-4 shrink-0 text-muted-foreground" />
                <label htmlFor="mobile-search" className="sr-only">
                  {t("searchLabel")}
                </label>
                <input
                  id="mobile-search"
                  name="q"
                  type="search"
                  placeholder={t("searchPlaceholder")}
                  className="h-9 min-w-0 flex-1 bg-transparent text-sm outline-none placeholder:text-muted-foreground/75"
                />
                <button
                  type="submit"
                  aria-label={t("searchLabel")}
                  className="flex size-8 shrink-0 items-center justify-center rounded-full bg-forest text-cream"
                >
                  <ArrowRight className="size-4" />
                </button>
              </form>

              <Link
                href={accountHref}
                onClick={() => setOpen(false)}
                className="flex items-center gap-3 rounded-2xl border border-border/70 bg-card px-3.5 py-3 transition-colors hover:border-forest/25"
              >
                <span className="flex size-9 items-center justify-center rounded-full bg-forest/8 text-forest">
                  <UserRound className="size-4" strokeWidth={1.8} />
                </span>
                <span className="min-w-0 flex-1">
                  <span className="block truncate text-[13px] font-semibold text-forest-deep">
                    {status === "authenticated" && user
                      ? user.full_name
                      : t("loginCta")}
                  </span>
                  <span className="mt-0.5 block text-[10px] text-muted-foreground">
                    {status === "authenticated"
                      ? t("account")
                      : t("loginHint")}
                  </span>
                </span>
                <ArrowRight className="size-4 shrink-0 text-forest/35" />
              </Link>

              <nav aria-label={navT("home")} className="grid gap-0.5">
                {navItems.map((item) => (
                  <Link
                    key={item.key}
                    href={item.href}
                    onClick={() => setOpen(false)}
                    className={cn(
                      "flex items-center justify-between rounded-xl px-3 py-2.5 text-sm font-semibold transition-colors",
                      isActive(item.href)
                        ? "bg-forest/8 text-forest"
                        : "text-forest/70 hover:bg-forest/5 hover:text-forest",
                    )}
                  >
                    {navT(item.key)}
                    <ArrowRight className="size-4 text-forest/35" />
                  </Link>
                ))}
              </nav>

              <div>
                <p className="px-3 text-[9px] font-bold uppercase tracking-[0.18em] text-muted-foreground">
                  {categoryT("eyebrow")}
                </p>
                <div className="mt-2 grid grid-cols-2 gap-2">
                  {categories.map((category) => (
                    <Link
                      key={category.slug}
                      href={`/categories/${category.slug}`}
                      onClick={() => setOpen(false)}
                      className="rounded-xl border border-border/70 bg-card px-3 py-2.5 text-xs font-semibold text-forest/80 transition-colors hover:border-forest/25 hover:text-forest"
                    >
                      {category.name[locale]}
                    </Link>
                  ))}
                </div>
              </div>

              <div className="flex items-center justify-between border-t border-border/70 pt-4">
                <span className="text-[10px] font-semibold uppercase tracking-[0.16em] text-muted-foreground">
                  বাংলা / English
                </span>
                <LocaleSwitcher />
              </div>
            </div>
          </div>
        ) : null}
      </header>
    </>
  );
}
