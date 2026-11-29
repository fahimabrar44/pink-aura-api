"use client";

import {
  ArrowRight,
  LayoutDashboard,
  LifeBuoy,
  Loader2,
  LogOut,
  MapPin,
  Package,
  ShieldCheck,
  UserRound,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useState, type ReactNode } from "react";

import { Badge } from "@/components/ui/badge";
import { Button, buttonVariants } from "@/components/ui/button";
import { Card, CardContent } from "@/components/ui/card";
import { PageTitle } from "@/components/page-title";
import { Link, usePathname, useRouter } from "@/i18n/navigation";
import { logout, useAuth } from "@/lib/auth-store";
import type { Locale } from "@/lib/catalog";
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

  const initial = user.full_name.trim().charAt(0) || "P";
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
        <PageTitle
          eyebrow={t("eyebrow")}
          title={t("welcome", { name: user.full_name.split(" ")[0] })}
          description={`${user.email ?? user.phone} · ${t("accountSince", {
            date: formatDate(user.created_at, locale),
          })}`}
          action={
            <Badge
              variant="outline"
              className="border-forest/15 bg-card text-[9px] uppercase tracking-[0.08em] text-forest/70"
            >
              {user.role.replaceAll("_", " ")}
            </Badge>
          }
        />

        <div className="mt-7 grid gap-5 lg:grid-cols-[236px_minmax(0,1fr)] lg:items-start lg:gap-7">
          <aside className="space-y-3 lg:sticky lg:top-28">
            <Card className="border-border/70 py-0 shadow-xs">
              <CardContent className="p-4">
                <div className="flex items-center gap-3">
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
              </CardContent>
            </Card>

            <nav
              aria-label={t("eyebrow")}
              className="grid grid-cols-2 gap-1 rounded-[1.2rem] border border-border/70 bg-card p-1.5 shadow-xs md:grid-cols-1 md:gap-0.5"
            >
              {visibleNavItems.map((item) => {
                const active = isActive(item.href);

                return (
                  <Link
                    key={item.href}
                    href={item.href}
                    aria-current={active ? "page" : undefined}
                    className={buttonVariants({
                      variant: active ? "default" : "ghost",
                      className: cn(
                        "h-10 w-full justify-center gap-2 rounded-xl px-3 text-[11.5px] font-semibold md:justify-start md:text-[12px]",
                        active
                          ? "bg-forest text-cream shadow-sm hover:bg-forest-deep"
                          : "text-forest/65 hover:bg-forest/5 hover:text-forest",
                      ),
                    })}
                  >
                    <item.icon className="size-3.5 shrink-0" strokeWidth={1.9} />
                    <span className="truncate">{t(item.key)}</span>
                  </Link>
                );
              })}
            </nav>

            <Button
              type="button"
              variant="ghost"
              onClick={() => void handleLogout()}
              disabled={loggingOut}
              className="h-10 w-full justify-center gap-2 rounded-[1.2rem] border border-border/70 bg-card text-[11px] font-semibold text-muted-foreground shadow-xs hover:border-clay/30 hover:text-clay"
            >
              <LogOut className="size-3.5" />
              {t("logout")}
            </Button>

            {pathname !== "/account" ? (
              <Card className="hidden border-border/70 py-0 shadow-xs lg:block">
                <CardContent className="p-4">
                  <p className="flex items-center gap-1.5 text-[11px] font-semibold text-forest-deep">
                    <LifeBuoy className="size-3.5 text-clay" strokeWidth={1.9} />
                    {t("supportTitle")}
                  </p>
                  <p className="mt-1 text-[10.5px] leading-4 text-muted-foreground">
                    {t("supportText")}
                  </p>
                  <Link
                    href="/contact"
                    className="mt-2 inline-flex items-center gap-1 text-[10.5px] font-semibold text-forest transition-colors hover:text-forest-deep"
                  >
                    {t("supportCta")}
                    <ArrowRight className="size-3" />
                  </Link>
                </CardContent>
              </Card>
            ) : null}
          </aside>

          <div className="min-w-0">{children}</div>
        </div>
      </div>
    </div>
  );
}
