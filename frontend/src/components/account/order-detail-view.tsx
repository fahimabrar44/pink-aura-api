"use client";

import {
  AlertCircle,
  ArrowLeft,
  CheckCircle2,
  CreditCard,
  MapPin,
  Package,
  Truck,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useParams } from "next/navigation";
import { useEffect, useState } from "react";

import { Link } from "@/i18n/navigation";
import { ApiError, type OrderDetail } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import type { Locale } from "@/lib/catalog";
import {
  formatDate,
  formatDateTime,
  formatPrice,
} from "@/lib/format";
import { orderStatusKey, orderStatusTone } from "@/lib/order-status";

export function OrderDetailView() {
  const t = useTranslations("Account");
  const locale = useLocale() as Locale;
  const params = useParams<{ id: string }>();
  const [order, setOrder] = useState<OrderDetail | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState("");

  useEffect(() => {
    let cancelled = false;

    if (!params.id) {
      return;
    }

    (async () => {
      try {
        const response = await authorizedRequest<{ order: OrderDetail }>(
          `/account/orders/${params.id}`,
        );
        if (!cancelled) {
          setOrder(response.order);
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
  }, [params.id, t]);

  if (loading) {
    return (
      <div className="space-y-3">
        <div className="h-24 animate-pulse rounded-[1.4rem] bg-muted" />
        <div className="h-48 animate-pulse rounded-[1.4rem] bg-muted" />
      </div>
    );
  }

  if (error || !order) {
    return (
      <div className="rounded-[1.5rem] border border-border/70 bg-card p-6 text-center">
        <AlertCircle className="mx-auto size-7 text-clay" />
        <p className="mt-2 text-[12px] font-medium text-clay">
          {error || t("ordersDescription")}
        </p>
        <Link
          href="/account/orders"
          className="mt-3 inline-flex items-center gap-1.5 text-[11px] font-semibold text-forest underline underline-offset-4"
        >
          <ArrowLeft className="size-3.5" />
          {t("backToOrders")}
        </Link>
      </div>
    );
  }

  const address = order.shipping_address as Record<string, unknown>;
  const addressLine = [
    address.address_line,
    address.thana,
    address.district,
    address.division,
  ]
    .filter((part): part is string => typeof part === "string" && part.length > 0)
    .join(", ");

  return (
    <div className="space-y-4">
      <Link
        href="/account/orders"
        className="inline-flex items-center gap-1.5 text-[11px] font-semibold text-forest/65 transition-colors hover:text-forest"
      >
        <ArrowLeft className="size-3.5" />
        {t("backToOrders")}
      </Link>

      <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs sm:p-5">
        <div className="flex flex-wrap items-start justify-between gap-3">
          <div>
            <p className="text-[9px] font-bold uppercase tracking-[0.16em] text-muted-foreground">
              {t("orderDetailTitle")}
            </p>
            <div className="mt-1 flex flex-wrap items-center gap-2">
              <h2 className="font-display text-xl font-semibold text-forest-deep">
                {order.order_number}
              </h2>
              <span
                className={`rounded-full px-2 py-0.5 text-[9px] font-bold ${orderStatusTone(order.status)}`}
              >
                {t(`statuses.${orderStatusKey(order.status)}`)}
              </span>
            </div>
            <p className="mt-1 text-[10.5px] text-muted-foreground">
              {formatDate(order.placed_at, locale)}
            </p>
          </div>
          <div className="text-right">
            <p className="text-[9px] uppercase tracking-[0.12em] text-muted-foreground">
              {t("total")}
            </p>
            <p className="mt-0.5 text-lg font-bold text-forest">
              {formatPrice(order.total, locale)}
            </p>
            <p className="mt-0.5 flex items-center justify-end gap-1 text-[9.5px] text-muted-foreground">
              <CreditCard className="size-3" />
              {t(`statuses.${order.payment_status === "paid" ? "paid" : order.payment_status === "failed" ? "failed" : "unpaid"}`)}
            </p>
          </div>
        </div>
      </div>

      <div className="grid gap-4 md:grid-cols-[1.4fr_0.6fr] md:items-start">
        <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs sm:p-5">
          <h3 className="flex items-center gap-2 font-display text-lg font-semibold text-forest-deep">
            <Package className="size-4 text-forest/50" />
            {t("orderItems")}
          </h3>
          <ul className="mt-3 divide-y divide-border/60">
            {order.items.map((item) => (
              <li key={item.id} className="flex items-start justify-between gap-4 py-3">
                <div className="min-w-0">
                  <p className="text-[12px] font-semibold text-forest-deep">
                    {item.product_name}
                  </p>
                  <p className="mt-0.5 text-[10.5px] text-muted-foreground">
                    {item.variant_name} · ×{item.quantity}
                  </p>
                </div>
                <p className="shrink-0 text-[11.5px] font-semibold text-forest">
                  {formatPrice(item.line_total, locale)}
                </p>
              </li>
            ))}
          </ul>

          <dl className="mt-2 space-y-2 border-t border-border/60 pt-3 text-[11.5px]">
            <div className="flex justify-between gap-4">
              <dt className="text-muted-foreground">{t("subtotal")}</dt>
              <dd className="font-semibold text-forest-deep">
                {formatPrice(order.subtotal, locale)}
              </dd>
            </div>
            <div className="flex justify-between gap-4">
              <dt className="text-muted-foreground">{t("shipping")}</dt>
              <dd className="text-forest-deep">
                {formatPrice(order.shipping_fee, locale)}
              </dd>
            </div>
            {order.discount > 0 ? (
              <div className="flex justify-between gap-4">
                <dt className="text-muted-foreground">Discount</dt>
                <dd className="text-clay">
                  −{formatPrice(order.discount, locale)}
                </dd>
              </div>
            ) : null}
            <div className="flex justify-between gap-4 border-t border-border/60 pt-2">
              <dt className="font-semibold text-forest-deep">{t("total")}</dt>
              <dd className="text-[13px] font-bold text-forest-deep">
                {formatPrice(order.total, locale)}
              </dd>
            </div>
          </dl>
        </div>

        <div className="space-y-4">
          <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs">
            <h3 className="flex items-center gap-2 text-[11px] font-semibold text-forest-deep">
              <MapPin className="size-3.5 text-forest/50" />
              {t("shippingAddress")}
            </h3>
            <p className="mt-2 text-[11.5px] font-semibold text-forest-deep">
              {String(address.recipient ?? "")}
            </p>
            <p className="mt-1 text-[11px] leading-5 text-muted-foreground">
              {addressLine}
              {address.postcode ? ` - ${String(address.postcode)}` : ""}
            </p>
            <p className="mt-1 text-[11px] text-muted-foreground">
              {String(address.phone ?? "")}
            </p>
          </div>

          <div className="rounded-[1.5rem] border border-border/70 bg-card p-4 shadow-xs">
            <h3 className="flex items-center gap-2 text-[11px] font-semibold text-forest-deep">
              <Truck className="size-3.5 text-forest/50" />
              {t("orderTimeline")}
            </h3>
            {order.status_history.length === 0 ? (
              <p className="mt-2 text-[11px] text-muted-foreground">
                {t("ordersDescription")}
              </p>
            ) : (
              <ol className="mt-3 space-y-3">
                {order.status_history.map((entry) => (
                  <li
                    key={`${entry.to_status}-${entry.created_at}`}
                    className="flex gap-2.5"
                  >
                    <span className="mt-0.5 flex size-5 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest">
                      <CheckCircle2 className="size-3" />
                    </span>
                    <div className="min-w-0">
                      <p className="text-[11px] font-semibold text-forest-deep">
                        {t(`statuses.${orderStatusKey(entry.to_status)}`)}
                      </p>
                      <p className="text-[9.5px] text-muted-foreground">
                        {formatDateTime(entry.created_at, locale)}
                      </p>
                      {entry.note ? (
                        <p className="mt-0.5 text-[10px] leading-4 text-muted-foreground">
                          {entry.note}
                        </p>
                      ) : null}
                    </div>
                  </li>
                ))}
              </ol>
            )}
          </div>
        </div>
      </div>
    </div>
  );
}
