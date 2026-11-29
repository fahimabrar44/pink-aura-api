"use client";

import {
  ArrowRight,
  Banknote,
  RotateCcw,
  ShieldCheck,
  ShoppingBag,
  Trash2,
  Truck,
} from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { ProductMedia } from "@/components/product-media";
import { QuantityStepper } from "@/components/quantity-stepper";
import { Link } from "@/i18n/navigation";
import { FREE_SHIPPING_THRESHOLD } from "@/lib/catalog";
import { formatPrice } from "@/lib/format";
import { container } from "@/lib/styles";
import { buttonVariants } from "@/components/ui/button";
import { cn } from "@/lib/utils";

import { useCart } from "./cart-store";

const categoryNameKey = {
  supplements: "items.supplements.name",
  skincare: "items.skincare.name",
  haircare: "items.haircare.name",
  wellness: "items.wellness.name",
} as const;

function CartSkeleton() {
  return (
    <div
      aria-busy="true"
      className="mt-10 grid animate-pulse gap-6 md:grid-cols-[minmax(0,1fr)_330px] lg:gap-8"
    >
      <div className="space-y-3">
        {Array.from({ length: 2 }).map((_, index) => (
          <div
            key={index}
            className="flex gap-4 rounded-2xl border border-border/60 bg-card p-4"
          >
            <div className="size-24 rounded-xl bg-muted" />
            <div className="flex-1 space-y-2 py-1">
              <div className="h-3 w-20 rounded bg-muted" />
              <div className="h-4 w-48 rounded bg-muted" />
              <div className="h-3 w-24 rounded bg-muted" />
            </div>
          </div>
        ))}
      </div>
      <div className="h-80 rounded-[1.8rem] border border-border/60 bg-card" />
    </div>
  );
}

export function CartView() {
  const t = useTranslations("Cart");
  const categoryT = useTranslations("Categories");
  const trustT = useTranslations("Trust");
  const locale = useLocale();
  const { detailedLines, subtotal, hydrated, remove, setQuantity, clear } =
    useCart();

  const categoryLabel = (product: (typeof detailedLines)[number]["product"]) =>
    product.categoryName?.[locale] ??
    (categoryNameKey[product.category as keyof typeof categoryNameKey]
      ? categoryT(
          categoryNameKey[product.category as keyof typeof categoryNameKey],
        )
      : product.category);

  const count = detailedLines.reduce((total, line) => total + line.quantity, 0);
  const remainingForFreeShipping = Math.max(
    0,
    FREE_SHIPPING_THRESHOLD - subtotal,
  );
  const freeShippingProgress = Math.min(
    100,
    Math.round((subtotal / FREE_SHIPPING_THRESHOLD) * 100),
  );

  return (
    <div className={cn(container, "py-10 sm:py-14")}>
      <div className="max-w-2xl">
        <p className="text-[10px] font-bold uppercase tracking-[0.22em] text-clay">
          {t("itemCount", { count })}
        </p>
        <h1 className="mt-2 font-display text-3xl font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-4xl">
          {t("title")}
        </h1>
        <p className="mt-2 text-sm leading-6 text-muted-foreground">
          {t("subtitle")}
        </p>
      </div>

      {!hydrated ? <CartSkeleton /> : null}

      {hydrated && detailedLines.length === 0 ? (
        <div className="mt-10 rounded-[2rem] border border-dashed border-forest/20 bg-card/60 px-6 py-14 text-center sm:py-20">
          <span className="mx-auto flex size-16 items-center justify-center rounded-full bg-forest/8 text-forest">
            <ShoppingBag className="size-7" strokeWidth={1.6} />
          </span>
          <h2 className="mt-5 font-display text-2xl font-semibold text-forest-deep">
            {t("emptyTitle")}
          </h2>
          <p className="mx-auto mt-2 max-w-md text-sm leading-6 text-muted-foreground">
            {t("emptyDescription")}
          </p>
          <Link
            href="/shop"
            className={buttonVariants({
              className:
                "mt-6 h-11 rounded-full bg-forest px-6 text-sm font-semibold text-cream hover:bg-forest-deep",
            })}
          >
            {t("continueShopping")}
            <ArrowRight className="size-4" />
          </Link>
        </div>
      ) : null}

      {hydrated && detailedLines.length > 0 ? (
        <div className="mt-8 grid gap-6 md:grid-cols-[minmax(0,1fr)_330px] md:items-start lg:gap-8 xl:grid-cols-[minmax(0,1fr)_380px]">
          <div>
            <div className="flex items-center justify-between gap-4">
              <p className="text-xs font-semibold uppercase tracking-[0.14em] text-muted-foreground">
                {t("itemCount", { count })}
              </p>
              <button
                type="button"
                onClick={clear}
                className="text-[11px] font-medium text-muted-foreground transition-colors hover:text-clay"
              >
                {t("clear")}
              </button>
            </div>

            <ul className="mt-3 space-y-3">
              {detailedLines.map(({ key, product, quantity, variant, unitPrice }) => (
                <li
                  key={key}
                  className="flex gap-3 rounded-2xl border border-border/70 bg-card p-3 shadow-xs sm:gap-4 sm:p-4"
                >
                  <Link
                    href={`/product/${product.slug}`}
                    className="w-24 shrink-0 sm:w-28"
                  >
                    <ProductMedia
                      src={product.imageUrl}
                      alt={product.name[locale]}
                      kind={product.kind}
                      tone={product.tone}
                      label={product.packLabel}
                      className="aspect-square w-full rounded-xl"
                    />
                  </Link>

                  <div className="flex min-w-0 flex-1 flex-col">
                    <div className="flex items-start justify-between gap-3">
                      <div className="min-w-0">
                        <p className="text-[9px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                          {categoryLabel(product)}
                        </p>
                        <Link
                          href={`/product/${product.slug}`}
                          className="mt-0.5 block font-display text-base font-semibold leading-snug text-forest-deep transition-colors hover:text-forest sm:text-lg"
                        >
                          {product.name[locale]}
                        </Link>
                        <p className="mt-0.5 text-[11px] text-muted-foreground">
                          {variant?.name ?? product.size[locale]} ·{" "}
                          {formatPrice(unitPrice, locale)}
                        </p>
                      </div>

                      <button
                        type="button"
                        onClick={() => remove(key)}
                        aria-label={`${t("remove")} — ${product.name[locale]}`}
                        className="flex size-7 shrink-0 items-center justify-center rounded-full text-muted-foreground transition-colors hover:bg-clay/10 hover:text-clay"
                      >
                        <Trash2 className="size-3.5" strokeWidth={1.8} />
                      </button>
                    </div>

                    <div className="mt-auto flex items-end justify-between gap-3 pt-3">
                      <QuantityStepper
                        compact
                        value={quantity}
                        onChange={(next) => setQuantity(key, next)}
                        min={1}
                        max={20}
                      />
                      <p className="text-sm font-bold text-forest-deep">
                        {formatPrice(unitPrice * quantity, locale)}
                      </p>
                    </div>
                  </div>
                </li>
              ))}
            </ul>
          </div>

          <aside className="md:sticky md:top-28">
            <div className="rounded-[1.8rem] border border-border/70 bg-card p-5 shadow-sm sm:p-6">
              <h2 className="font-display text-xl font-semibold text-forest-deep">
                {t("summaryTitle")}
              </h2>
              <p className="mt-1 text-[11px] text-muted-foreground">
                {t("itemCount", { count })}
              </p>

              <dl className="mt-5 space-y-3 text-sm">
                <div className="flex items-center justify-between gap-4">
                  <dt className="text-muted-foreground">{t("subtotal")}</dt>
                  <dd className="font-semibold text-forest-deep">
                    {formatPrice(subtotal, locale)}
                  </dd>
                </div>
                <div className="flex items-center justify-between gap-4">
                  <dt className="text-muted-foreground">{t("shipping")}</dt>
                  <dd className="text-[11px] text-muted-foreground">
                    {t("shippingAtCheckout")}
                  </dd>
                </div>
              </dl>

              <div className="mt-4 rounded-2xl bg-sand/60 p-3">
                <p className="text-[11px] font-medium leading-5 text-forest/75">
                  {remainingForFreeShipping > 0
                    ? t("freeShippingProgress", {
                        amount: formatPrice(remainingForFreeShipping, locale),
                      })
                    : t("freeShippingReached")}
                </p>
                <div className="mt-2 h-1.5 overflow-hidden rounded-full bg-forest/10">
                  <div
                    className="h-full rounded-full bg-clay transition-[width] duration-500"
                    style={{ width: `${freeShippingProgress}%` }}
                  />
                </div>
              </div>

              <div className="mt-4 flex items-baseline justify-between border-t border-border/70 pt-4">
                <span className="text-sm font-semibold text-forest-deep">
                  {t("total")}
                </span>
                <span className="text-xl font-bold text-forest">
                  {formatPrice(subtotal, locale)}
                </span>
              </div>

              <Link
                href="/checkout"
                className={buttonVariants({
                  className:
                    "mt-4 h-11 w-full rounded-full bg-forest text-sm font-semibold text-cream hover:bg-forest-deep",
                })}
              >
                {t("checkout")}
                <ArrowRight className="size-4" strokeWidth={2} />
              </Link>

              <Link
                href="/shop"
                className="mt-2 flex h-10 items-center justify-center rounded-full text-[11px] font-semibold text-forest/70 transition-colors hover:text-forest"
              >
                {t("continueShopping")}
              </Link>

              <div className="mt-4 flex items-start gap-2 rounded-2xl bg-forest/5 p-3">
                <Banknote
                  className="mt-0.5 size-4 shrink-0 text-forest"
                  strokeWidth={1.8}
                />
                <p className="text-[11px] leading-5 text-forest/70">
                  {t("codNote")}
                </p>
              </div>

              <ul className="mt-4 grid gap-2 border-t border-border/60 pt-4 text-[10px] font-medium text-muted-foreground">
                <li className="flex items-center gap-2">
                  <ShieldCheck className="size-3.5 text-forest" />
                  {trustT("items.authentic.title")}
                </li>
                <li className="flex items-center gap-2">
                  <Truck className="size-3.5 text-forest" />
                  {trustT("items.delivery.title")}
                </li>
                <li className="flex items-center gap-2">
                  <RotateCcw className="size-3.5 text-forest" />
                  {trustT("items.returns.title")}
                </li>
              </ul>
            </div>
          </aside>
        </div>
      ) : null}
    </div>
  );
}
