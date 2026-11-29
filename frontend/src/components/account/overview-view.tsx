"use client";

import {
  ArrowRight,
  MapPin,
  Package,
  Phone,
  Truck,
  UserRound,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useState } from "react";

import { Badge } from "@/components/ui/badge";
import { buttonVariants } from "@/components/ui/button";
import { Card, CardContent } from "@/components/ui/card";
import { Link } from "@/i18n/navigation";
import type { Address, OrderSummary } from "@/lib/api";
import { authorizedRequest, useAuth } from "@/lib/auth-store";
import type { Locale } from "@/lib/catalog";
import { formatDate, formatNumber, formatPrice } from "@/lib/format";
import { orderStatusKey, orderStatusTone } from "@/lib/order-status";
import { cn } from "@/lib/utils";

export function AccountOverview() {
  const t = useTranslations("Account");
  const locale = useLocale() as Locale;
  const { user } = useAuth();
  const [orders, setOrders] = useState<OrderSummary[]>([]);
  const [addresses, setAddresses] = useState<Address[]>([]);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    let cancelled = false;

    (async () => {
      try {
        const [ordersResponse, addressesResponse] = await Promise.all([
          authorizedRequest<{ orders: OrderSummary[] }>(
            "/account/orders?limit=10",
          ),
          authorizedRequest<{ addresses: Address[] }>("/account/addresses"),
        ]);

        if (!cancelled) {
          setOrders(ordersResponse.orders ?? []);
          setAddresses(addressesResponse.addresses ?? []);
        }
      } catch {
        // Keep the dashboard usable even if a secondary panel fails.
      } finally {
        if (!cancelled) {
          setLoading(false);
        }
      }
    })();

    return () => {
      cancelled = true;
    };
  }, []);

  if (!user) {
    return null;
  }

  const recentOrders = orders.slice(0, 3);
  const stats = [
    {
      label: t("totalOrders"),
      value: loading ? "—" : formatNumber(orders.length, locale),
      icon: Package,
      href: "/account/orders",
    },
    {
      label: t("savedAddresses"),
      value: loading ? "—" : formatNumber(addresses.length, locale),
      icon: MapPin,
      href: "/account/addresses",
    },
    {
      label: t("profile"),
      value: user.full_name,
      icon: UserRound,
      href: "/account/profile",
    },
  ];

  return (
    <div className="space-y-4">
      <div className="grid gap-3 sm:grid-cols-3">
        {stats.map((stat) => (
          <Card
            key={stat.label}
            className="border-border/70 py-0 shadow-xs transition-colors hover:border-forest/20"
          >
            <CardContent className="p-4">
              <Link href={stat.href} className="block">
                <span className="flex size-8 items-center justify-center rounded-full bg-forest/8 text-forest">
                  <stat.icon className="size-4" strokeWidth={1.8} />
                </span>
                <p className="mt-3 truncate font-display text-lg font-semibold text-forest-deep">
                  {stat.value}
                </p>
                <p className="mt-0.5 text-[10px] font-medium text-muted-foreground">
                  {stat.label}
                </p>
              </Link>
            </CardContent>
          </Card>
        ))}
      </div>

      <Card className="border-border/70 py-0 shadow-xs">
        <CardContent className="p-4 sm:p-5">
          <div className="flex items-center justify-between gap-3">
            <div>
              <p className="font-display text-lg font-semibold text-forest-deep">
                {t("recentOrders")}
              </p>
              <p className="mt-0.5 text-[10.5px] text-muted-foreground">
                {t("ordersDescription")}
              </p>
            </div>
            <Link
              href="/account/orders"
              className="inline-flex items-center gap-1 text-[10.5px] font-semibold text-forest hover:text-clay"
            >
              {t("orders")}
              <ArrowRight className="size-3.5" />
            </Link>
          </div>

          {loading ? (
            <div className="mt-4 space-y-2">
              {Array.from({ length: 2 }).map((_, index) => (
                <div key={index} className="h-16 animate-pulse rounded-xl bg-muted" />
              ))}
            </div>
          ) : recentOrders.length === 0 ? (
            <div className="mt-4 rounded-2xl border border-dashed border-forest/15 px-4 py-8 text-center">
              <Package className="mx-auto size-6 text-forest/30" strokeWidth={1.5} />
              <p className="mt-2 text-[12px] font-semibold text-forest-deep">
                {t("noOrders")}
              </p>
              <p className="mx-auto mt-1 max-w-xs text-[10.5px] leading-5 text-muted-foreground">
                {t("noOrdersDescription")}
              </p>
              <Link
                href="/shop"
                className={buttonVariants({
                  size: "sm",
                  className: "mt-3 h-9 rounded-full px-4 text-[10.5px]",
                })}
              >
                {t("shopCta")}
                <ArrowRight className="size-3" />
              </Link>
            </div>
          ) : (
            <ul className="mt-3 space-y-2">
              {recentOrders.map((order) => (
                <li key={order.id}>
                  <Link
                    href={`/account/orders/${order.id}`}
                    className="flex flex-wrap items-center gap-x-4 gap-y-2 rounded-xl border border-border/60 px-3 py-2.5 transition-colors hover:border-forest/20 hover:bg-forest/[0.02]"
                  >
                    <span className="flex items-center gap-2 text-[11px] font-semibold text-forest-deep">
                      <Truck className="size-3.5 text-forest/50" />
                      {order.order_number}
                    </span>
                    <Badge
                      variant="outline"
                      className={cn(
                        "h-5 border-transparent px-2 text-[9px] font-bold uppercase tracking-[0.06em]",
                        orderStatusTone(order.status),
                      )}
                    >
                      {t(`statuses.${orderStatusKey(order.status)}`)}
                    </Badge>
                    <span className="ml-auto text-[10px] text-muted-foreground">
                      {formatDate(order.placed_at, locale)}
                    </span>
                    <span className="text-[11px] font-bold text-forest">
                      {formatPrice(order.total, locale)}
                    </span>
                  </Link>
                </li>
              ))}
            </ul>
          )}
        </CardContent>
      </Card>

      <div className="grid gap-3 sm:grid-cols-2">
        <Card className="border-border/70 py-0 shadow-xs">
          <CardContent className="p-4">
            <p className="text-[9px] font-bold uppercase tracking-[0.16em] text-muted-foreground">
              {t("quickLinks")}
            </p>
            <div className="mt-2.5 grid gap-1">
              <Link
                href="/account/addresses"
                className="flex items-center gap-2 rounded-lg px-1.5 py-2 text-[11.5px] font-medium text-forest/70 transition-colors hover:bg-forest/5 hover:text-forest"
              >
                <MapPin className="size-3.5" />
                {t("addressesTitle")}
                <ArrowRight className="ml-auto size-3 text-forest/30" />
              </Link>
              <Link
                href="/account/profile"
                className="flex items-center gap-2 rounded-lg px-1.5 py-2 text-[11.5px] font-medium text-forest/70 transition-colors hover:bg-forest/5 hover:text-forest"
              >
                <UserRound className="size-3.5" />
                {t("profileTitle")}
                <ArrowRight className="ml-auto size-3 text-forest/30" />
              </Link>
            </div>
          </CardContent>
        </Card>

        <Card className="border-forest-deep bg-forest-deep py-0 text-cream shadow-xs">
          <CardContent className="p-5">
            <p className="font-display text-lg font-semibold">{t("supportTitle")}</p>
            <p className="mt-1 text-[11px] leading-5 text-cream/55">
              {t("supportText")}
            </p>
            <Link
              href="/contact"
              className={buttonVariants({
                size: "sm",
                className: "mt-3 h-9 rounded-full bg-gold px-4 text-[10px] font-bold uppercase tracking-[0.08em] text-forest-deep hover:bg-gold/85",
              })}
            >
              <Phone className="size-3.5" />
              {t("supportCta")}
            </Link>
          </CardContent>
        </Card>
      </div>
    </div>
  );
}
