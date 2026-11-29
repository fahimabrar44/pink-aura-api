"use client";

import {
  LayoutDashboard,
  MapPin,
  Package,
  ShieldCheck,
  UserRound,
  LogOut,
  Loader2,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useState, type ReactNode } from "react";

import { Link, usePathname, useRouter } from "@/i18n/navigation";
import type { Locale } from "@/lib/catalog";
import { logout, useAuth } from "@/lib/auth-store";
import { formatDate } from "@/lib/format";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const navItems = [
  { href: "/account", key: "overview", icon: LayoutDashboard },
  { href: "/account/orders", key: "orders", icon: Package },
  { href: "/account/addresses", key: "addresses", icon: MapPin },
  { href: "/account/profile", key: "profile", icon: UserRound },
] as const;

const staffRoles = ["support", "catalog_manager", "admin", "super_admin"];

export function AccountShell({ children }: { children: ReactNode }) {
  const t = useTranslations("Account");
  const locale = useLocale() as Locale;
  const pathname = usePathname();
  const router = useRouter();
  const { status, user } = useAuth();
  const [loggingOut, setLoggingOut] = useState(false);

  useEffect(() => {
    if (status === "guest" && !loggingOut) {
      router.replace("/auth/login");
    }
  }, [loggingOut, router, status]);

  if (status !== "authenticated" || !user) {
    return (
      <div className={cn(container, "flex min-h-[50vh] items-center justify-center py-20")}>
        <span className="flex items-center gap-2 text-[12px] font-medium text-muted-foreground">
          <Loader2 className="size-4 animate-spin text-forest" />
          {t("loading")}
        </span>
      </div>
    );
  }

  const initial = user.full_name.trim().charAt(0) || "C";
  const visibleNavItems = staffRoles.includes(user.role)
    ? [
        ...navItems,
        { href: "/admin", key: "adminPanel", icon: ShieldCheck } as const,
      ]
    : navItems;

  function isActive(href: string) {
    if (href === "/account") {
      return pathname === href;
    }
    return pathname.startsWith(href);
  }

  async function handleLogout() {
    setLoggingOut(true);
    await logout();
    router.replace("/");
  }

  return (
    <div className={container}>
      <div className="py-8 sm:py-10">
        <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay">
          <span className="h-px w-5 bg-clay/60" />
          {t("eyebrow")}
        </p>
        <h1 className="mt-2 font-display text-[1.9rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.3rem]">
          {t("welcome", { name: user.full_name.split(" ")[0] })}
        </h1>
        <p className="mt-1.5 text-[12.5px] text-muted-foreground">
          {user.email ?? user.phone}
          {" · "}
          {t("accountSince", {
            date: formatDate(user.created_at, locale),
          })}
        </p>

        <div className="mt-7 grid gap-6 md:grid-cols-[224px_minmax(0,1fr)] md:items-start lg:gap-8">
          <aside className="md:sticky md:top-28">
            <div className="flex items-center gap-3 rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs">
              <span className="flex size-10 shrink-0 items-center justify-center rounded-full bg-forest font-display text-base font-semibold text-cream">
                {initial}
              </span>
              <div className="min-w-0">
                <p className="truncate text-[12.5px] font-semibold text-forest-deep">
                  {user.full_name}
                </p>
                <p className="mt-0.5 truncate text-[10px] text-muted-foreground">
                  {user.email ?? user.phone}
                </p>
              </div>
            </div>

            <nav
              aria-label={t("eyebrow")}
              className="mt-3 grid grid-cols-2 gap-1 rounded-[1.2rem] border border-border/70 bg-card p-1.5 shadow-xs md:grid-cols-1 md:gap-0.5"
            >
              {visibleNavItems.map((item) => (
                <Link
                  key={item.href}
                  href={item.href}
                  aria-current={isActive(item.href) ? "page" : undefined}
                  className={cn(
                    "flex min-w-0 items-center justify-center gap-2 rounded-xl px-3 py-2.5 text-center text-[11.5px] font-semibold transition-colors md:justify-start md:text-left md:text-[12px]",
                    isActive(item.href)
                      ? "bg-forest text-cream"
                      : "text-forest/65 hover:bg-forest/5 hover:text-forest",
                  )}
                >
                  <item.icon className="size-3.5 shrink-0" strokeWidth={1.9} />
                  <span className="truncate">{t(item.key)}</span>
                </Link>
              ))}
            </nav>

            <button
              type="button"
              onClick={handleLogout}
              className="mt-3 flex w-full items-center justify-center gap-2 rounded-[1.2rem] border border-border/70 bg-card px-3 py-2.5 text-[11px] font-semibold text-muted-foreground shadow-xs transition-colors hover:border-clay/30 hover:text-clay"
            >
              <LogOut className="size-3.5" />
              {t("logout")}
            </button>
          </aside>

          <div className="min-w-0">{children}</div>
        </div>
      </div>
    </div>
  );
}
