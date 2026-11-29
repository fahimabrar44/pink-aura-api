"use client";

import {
  AlertCircle,
  ArrowRight,
  CalendarDays,
  Package,
  ReceiptText,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useState } from "react";

import { Link } from "@/i18n/navigation";
import { ApiError, type OrderSummary } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import type { Locale } from "@/lib/catalog";
import { formatDate, formatPrice } from "@/lib/format";
import { orderStatusKey, orderStatusTone } from "@/lib/order-status";

export function OrdersView() {
  const t = useTranslations("Account");
  const locale = useLocale() as Locale;
  const [orders, setOrders] = useState<OrderSummary[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState("");

  useEffect(() => {
    let cancelled = false;

    (async () => {
      try {
        const response = await authorizedRequest<{ orders: OrderSummary[] }>(
          "/account/orders?limit=50",
        );
        if (!cancelled) {
          setOrders(response.orders ?? []);
        }
      } catch (caught) {
        if (!cancelled) {
          setError(
            caught instanceof ApiError ? caught.message : t("ordersDescription"),
          );
        }
      } finally {
        if (!cancelled) {
          setLoading(false);
        }
      }
    })();

    return () => {
      cancelled = true;
    };
  }, [t]);

  return (
    <div className="space-y-4">
      <div className="rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs sm:p-5">
        <div className="flex flex-col gap-3 sm:flex-row sm:items-center sm:justify-between">
          <div>
            <h2 className="font-display text-xl font-semibold text-forest-deep">
              {t("ordersTitle")}
            </h2>
            <p className="mt-0.5 text-[11.5px] text-muted-foreground">
              {t("ordersDescription")}
            </p>
          </div>
          <Link
            href="/shop"
            className="inline-flex h-10 w-full shrink-0 items-center justify-center gap-1.5 rounded-full border border-forest/20 px-4 text-[11px] font-semibold text-forest transition-colors hover:bg-forest/5 sm:h-9 sm:w-auto"
          >
            {t("shopCta")}
            <ArrowRight className="size-3.5" />
          </Link>
        </div>
      </div>

      {error ? (
        <p className="flex items-start gap-1.5 rounded-xl bg-clay/5 px-3 py-2.5 text-[11px] font-medium text-clay">
          <AlertCircle className="mt-0.5 size-3.5 shrink-0" />
          {error}
        </p>
      ) : null}

      {loading ? (
        <div className="space-y-2">
          {Array.from({ length: 3 }).map((_, index) => (
            <div
              key={index}
              className="h-24 animate-pulse rounded-[1.4rem] border border-border/60 bg-card"
            />
          ))}
        </div>
      ) : orders.length === 0 ? (
        <div className="rounded-[1.5rem] border border-dashed border-forest/15 bg-card/60 px-5 py-14 text-center">
          <Package className="mx-auto size-8 text-forest/25" strokeWidth={1.5} />
          <p className="mt-3 font-display text-xl font-semibold text-forest-deep">
            {t("noOrders")}
          </p>
          <p className="mx-auto mt-1 max-w-sm text-[11.5px] leading-5 text-muted-foreground">
            {t("noOrdersDescription")}
          </p>
          <Link
            href="/shop"
            className="mt-4 inline-flex h-9 items-center gap-1.5 rounded-full bg-forest px-4 text-[11px] font-semibold text-cream"
          >
            {t("shopCta")}
            <ArrowRight className="size-3" />
          </Link>
        </div>
      ) : (
        <ul className="space-y-3">
          {orders.map((order) => (
            <li key={order.id}>
              <Link
                href={`/account/orders/${order.id}`}
                className="group flex flex-col gap-3 rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs transition-colors hover:border-forest/20 sm:flex-row sm:items-center sm:gap-5 sm:p-5"
              >
                <span className="flex size-10 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest">
                  <ReceiptText className="size-4" strokeWidth={1.7} />
                </span>

                <div className="min-w-0 flex-1">
                  <div className="flex flex-wrap items-center gap-2">
                    <p className="text-[12.5px] font-semibold text-forest-deep">
                      {t("orderNumber")} {order.order_number}
                    </p>
                    <span
                      className={`rounded-full px-2 py-0.5 text-[9px] font-bold ${orderStatusTone(order.status)}`}
                    >
                      {t(`statuses.${orderStatusKey(order.status)}`)}
                    </span>
                  </div>
                  <p className="mt-1 flex flex-wrap items-center gap-x-3 gap-y-1 text-[10px] text-muted-foreground">
                    <span className="flex items-center gap-1">
                      <CalendarDays className="size-3" />
                      {formatDate(order.placed_at, locale)}
                    </span>
                    <span>{t("items", { count: order.items_count })}</span>
                  </p>
                </div>

                <div className="flex items-center justify-between gap-4 sm:flex-col sm:items-end sm:gap-1">
                  <p className="text-[13px] font-bold text-forest">
                    {formatPrice(order.total, locale)}
                  </p>
                  <span className="flex items-center gap-1 text-[10px] font-semibold text-forest/60 transition-colors group-hover:text-forest">
                    {t("viewOrder")}
                    <ArrowRight className="size-3" />
                  </span>
                </div>
              </Link>
            </li>
          ))}
        </ul>
      )}
    </div>
  );
}
