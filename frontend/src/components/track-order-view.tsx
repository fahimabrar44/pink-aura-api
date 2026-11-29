"use client";

import {
  AlertCircle,
  CheckCircle2,
  Clock3,
  Loader2,
  MapPin,
  Search,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useState } from "react";

import {
  ApiError,
  apiRequest,
  type OrderDetail,
} from "@/lib/api";
import type { Locale } from "@/lib/catalog";
import { formatDateTime, formatPrice } from "@/lib/format";
import { orderStatusKey, orderStatusTone } from "@/lib/order-status";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const inputClass =
  "h-11 w-full rounded-xl border border-border/80 bg-background px-3.5 text-[13px] text-foreground outline-none transition placeholder:text-muted-foreground/60 focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10";

function addressField(address: Record<string, unknown>, key: string) {
  const value = address[key];
  return typeof value === "string" ? value : "";
}

export function TrackOrderView({ initialOrder = "" }: { initialOrder?: string }) {
  const t = useTranslations("TrackOrder");
  const accountT = useTranslations("Account");
  const locale = useLocale() as Locale;
  const [orderNumber, setOrderNumber] = useState(initialOrder);
  const [contact, setContact] = useState("");
  const [order, setOrder] = useState<OrderDetail | null>(null);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState(false);

  useEffect(() => {
    if (initialOrder) {
      return;
    }

    const value = new URLSearchParams(window.location.search).get("order");

    if (value) {
      // eslint-disable-next-line react-hooks/set-state-in-effect
      setOrderNumber(value.toUpperCase());
    }
  }, [initialOrder]);

  async function handleSubmit(event: React.FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError("");
    setOrder(null);

    if (!orderNumber.trim() || !contact.trim()) {
      setError(t("required"));
      return;
    }

    setBusy(true);

    try {
      const response = await apiRequest<{ order: OrderDetail }>("/orders/track", {
        method: "POST",
        body: {
          order_number: orderNumber.trim(),
          contact: contact.trim(),
        },
      });
      setOrder(response.order);
      window.scrollTo({ top: 220, behavior: "smooth" });
    } catch (caught) {
      setError(
        caught instanceof ApiError && caught.status === 404
          ? t("notFound")
          : caught instanceof ApiError
            ? caught.message
            : t("genericError"),
      );
    } finally {
      setBusy(false);
    }
  }

  const address = order
    ? [
        addressField(order.shipping_address, "address_line"),
        addressField(order.shipping_address, "thana"),
        addressField(order.shipping_address, "district"),
        addressField(order.shipping_address, "division"),
      ]
        .filter(Boolean)
        .join(", ")
    : "";

  return (
    <div className={cn(container, "py-10 sm:py-14")}>
      <div className="mx-auto max-w-2xl">
        <p className="text-[10px] font-bold uppercase tracking-[0.22em] text-clay">
          {t("eyebrow")}
        </p>
        <h1 className="mt-2 font-display text-3xl font-semibold leading-tight text-forest-deep sm:text-4xl">
          {t("title")}
        </h1>
        <p className="mt-3 max-w-xl text-sm leading-7 text-muted-foreground">
          {t("description")}
        </p>

        <form
          onSubmit={handleSubmit}
          noValidate
          className="mt-6 rounded-[1.8rem] border border-border/70 bg-card p-4 shadow-sm sm:p-6"
        >
          <div className="grid gap-3 sm:grid-cols-2">
            <label className="block">
              <span className="mb-1 block text-[10.5px] font-semibold text-forest-deep">
                {t("orderNumber")}
              </span>
              <input
                value={orderNumber}
                onChange={(event) => {
                  setOrderNumber(event.target.value.toUpperCase());
                  if (error) setError("");
                }}
                placeholder="CC-261129-0042"
                className={inputClass}
                autoComplete="off"
                required
              />
            </label>
            <label className="block">
              <span className="mb-1 block text-[10.5px] font-semibold text-forest-deep">
                {t("contact")}
              </span>
              <input
                value={contact}
                onChange={(event) => {
                  setContact(event.target.value);
                  if (error) setError("");
                }}
                placeholder={t("contactPlaceholder")}
                className={inputClass}
                autoComplete="tel"
                required
              />
            </label>
          </div>

          <div aria-live="polite" className="min-h-4">
            {error ? (
              <p className="mt-2 flex items-start gap-1.5 text-[11px] font-medium text-clay">
                <AlertCircle className="mt-0.5 size-3.5 shrink-0" />
                {error}
              </p>
            ) : null}
          </div>

          <button
            type="submit"
            disabled={busy}
            className="mt-3 inline-flex h-11 w-full items-center justify-center gap-2 rounded-full bg-forest text-sm font-semibold text-cream transition-colors hover:bg-forest-deep disabled:opacity-60 sm:w-auto sm:px-7"
          >
            {busy ? (
              <Loader2 className="size-4 animate-spin" />
            ) : (
              <Search className="size-4" />
            )}
            {busy ? t("tracking") : t("track")}
          </button>
        </form>

        {!order && !busy ? (
          <div className="mt-4 grid gap-2 sm:grid-cols-3">
            {[t("tip1"), t("tip2"), t("tip3")].map((tip) => (
              <p
                key={tip}
                className="rounded-2xl bg-sand/40 px-3.5 py-3 text-[10.5px] leading-5 text-forest/70"
              >
                {tip}
              </p>
            ))}
          </div>
        ) : null}

        {order ? (
          <section className="mt-6 overflow-hidden rounded-[2rem] border border-border/70 bg-card shadow-sm">
            <div className="border-b border-border/70 bg-sand/40 px-5 py-4 sm:px-6">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <div>
                  <p className="text-[9.5px] font-bold uppercase tracking-[0.18em] text-muted-foreground">
                    {t("orderNumber")}
                  </p>
                  <p className="mt-0.5 font-display text-xl font-semibold text-forest-deep">
                    {order.order_number}
                  </p>
                </div>
                <span
                  className={cn(
                    "rounded-full px-3 py-1 text-[10px] font-bold uppercase tracking-[0.1em]",
                    orderStatusTone(order.status),
                  )}
                >
                  {accountT(`statuses.${orderStatusKey(order.status)}`)}
                </span>
              </div>
              <p className="mt-1 flex items-center gap-1.5 text-[10.5px] text-muted-foreground">
                <Clock3 className="size-3" />
                {formatDateTime(order.placed_at, locale)}
              </p>
            </div>

            <div className="space-y-5 p-5 sm:p-6">
              <div className="grid gap-3 sm:grid-cols-2">
                <div className="rounded-2xl border border-border/70 p-3.5">
                  <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    {t("delivery")}
                  </p>
                  <p className="mt-1 flex items-start gap-1.5 text-[11px] leading-5 text-forest-deep">
                    <MapPin className="mt-0.5 size-3.5 shrink-0 text-forest" />
                    {address || "—"}
                  </p>
                </div>
                <div className="rounded-2xl border border-border/70 p-3.5">
                  <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    {t("payment")}
                  </p>
                  <p className="mt-1 text-[12px] font-semibold capitalize text-forest-deep">
                    {order.payment_provider === "cod"
                      ? t("cashOnDelivery")
                      : order.payment_provider ?? "—"}
                  </p>
                  <p className="mt-0.5 text-[10.5px] text-muted-foreground">
                    {order.payment_status} · {formatPrice(order.total, locale)}
                  </p>
                </div>
              </div>

              <div>
                <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  {t("items")}
                </p>
                <ul className="mt-2 divide-y divide-border/60 rounded-2xl border border-border/70">
                  {order.items.map((item) => (
                    <li
                      key={item.id}
                      className="flex items-center justify-between gap-3 px-3.5 py-2.5"
                    >
                      <span className="min-w-0">
                        <span className="block text-[11.5px] font-semibold text-forest-deep">
                          {item.product_name}
                        </span>
                        <span className="text-[10px] text-muted-foreground">
                          {item.variant_name} · {item.quantity} ×{" "}
                          {formatPrice(item.unit_price, locale)}
                        </span>
                      </span>
                      <span className="text-[11px] font-bold text-forest">
                        {formatPrice(item.line_total, locale)}
                      </span>
                    </li>
                  ))}
                </ul>
              </div>

              <div className="ml-auto max-w-xs space-y-1.5 text-[11.5px]">
                <div className="flex justify-between gap-4">
                  <span className="text-muted-foreground">{t("subtotal")}</span>
                  <span>{formatPrice(order.subtotal, locale)}</span>
                </div>
                <div className="flex justify-between gap-4">
                  <span className="text-muted-foreground">{t("shipping")}</span>
                  <span>{formatPrice(order.shipping_fee, locale)}</span>
                </div>
                {order.discount ? (
                  <div className="flex justify-between gap-4 text-clay">
                    <span>{t("discount")}</span>
                    <span>-{formatPrice(order.discount, locale)}</span>
                  </div>
                ) : null}
                <div className="flex justify-between gap-4 border-t border-border/70 pt-2 text-sm font-bold text-forest-deep">
                  <span>{t("total")}</span>
                  <span>{formatPrice(order.total, locale)}</span>
                </div>
              </div>

              {order.status_history.length > 0 ? (
                <div>
                  <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                    {t("timeline")}
                  </p>
                  <ol className="mt-2 space-y-2">
                    {order.status_history.map((event, index) => (
                      <li
                        key={`${event.to_status}-${index}`}
                        className="flex items-start gap-2.5"
                      >
                        <span
                          className={cn(
                            "mt-0.5 flex size-5 shrink-0 items-center justify-center rounded-full",
                            index === order.status_history.length - 1
                              ? "bg-forest text-cream"
                              : "bg-forest/8 text-forest",
                          )}
                        >
                          <CheckCircle2 className="size-3" />
                        </span>
                        <span className="min-w-0 flex-1">
                          <span className="block text-[11px] font-semibold text-forest-deep">
                            {accountT(`statuses.${orderStatusKey(event.to_status)}`)}
                          </span>
                          <span className="block text-[9.5px] text-muted-foreground">
                            {formatDateTime(event.created_at, locale)}
                          </span>
                        </span>
                      </li>
                    ))}
                  </ol>
                </div>
              ) : null}
            </div>
          </section>
        ) : null}
      </div>
    </div>
  );
}
