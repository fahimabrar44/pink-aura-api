"use client";

import { ArrowRight, Check, ShoppingBag } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";
import { useEffect, useRef, useState } from "react";

import { useCart } from "@/components/cart/cart-store";
import { QuantityStepper } from "@/components/quantity-stepper";
import { Button } from "@/components/ui/button";
import { useRouter } from "@/i18n/navigation";
import type { Locale, Product } from "@/lib/catalog";
import { discountPercent, formatPrice } from "@/lib/format";
import { cn } from "@/lib/utils";

export function ProductPurchase({ product }: { product: Product }) {
  const t = useTranslations("Product");
  const locale = useLocale() as Locale;
  const { add } = useCart();
  const router = useRouter();
  const variants = product.variants?.length ? product.variants : [];
  const initialVariant =
    variants.find((variant) => variant.inStock) ?? variants[0];
  const [selectedVariantId, setSelectedVariantId] = useState(
    initialVariant?.id ?? "",
  );
  const [quantity, setQuantity] = useState(1);
  const [added, setAdded] = useState(false);
  const timeout = useRef<ReturnType<typeof setTimeout> | null>(null);

  const selectedVariant =
    variants.find((variant) => variant.id === selectedVariantId) ??
    initialVariant;
  const unitPrice = selectedVariant?.price ?? product.price;
  const compareAtPrice =
    selectedVariant?.compareAtPrice ?? product.compareAtPrice;
  const discount = discountPercent(unitPrice, compareAtPrice);
  const inStock = selectedVariant ? selectedVariant.inStock : true;
  const maxQuantity = selectedVariant
    ? Math.min(20, Math.max(1, selectedVariant.stockAvailable))
    : 20;

  useEffect(() => {
    return () => {
      if (timeout.current !== null) {
        clearTimeout(timeout.current);
      }
    };
  }, []);

  function selectVariant(variantId: string) {
    setSelectedVariantId(variantId);
    setQuantity(1);
    setAdded(false);
  }

  function handleAdd() {
    if (!inStock) {
      return;
    }

    add(product, quantity, selectedVariant);
    setAdded(true);

    if (timeout.current !== null) {
      clearTimeout(timeout.current);
    }

    timeout.current = setTimeout(() => setAdded(false), 1800);
  }

  function handleBuyNow() {
    if (!inStock) {
      return;
    }

    add(product, quantity, selectedVariant);
    router.push("/cart");
  }

  return (
    <div>
      <div className="mt-5 flex flex-wrap items-baseline gap-x-3 gap-y-1">
        <span className="text-2xl font-bold text-forest-deep sm:text-3xl">
          {formatPrice(unitPrice, locale)}
        </span>
        {compareAtPrice ? (
          <span className="text-sm text-muted-foreground line-through">
            {formatPrice(compareAtPrice, locale)}
          </span>
        ) : null}
        {discount !== null ? (
          <span className="rounded-full bg-clay px-2 py-0.5 text-[10px] font-bold text-cream">
            -{discount}%
          </span>
        ) : null}
      </div>
      <p className="mt-1 text-[11px] text-muted-foreground">
        {selectedVariant?.name ?? product.size[locale]}
      </p>

      {variants.length > 1 ? (
        <div className="mt-6">
          <span className="text-xs font-semibold uppercase tracking-[0.14em] text-muted-foreground">
            {t("variantLabel")}
          </span>
          <div
            role="radiogroup"
            aria-label={t("variantLabel")}
            className="mt-2 grid grid-cols-2 gap-2 sm:flex sm:flex-wrap"
          >
            {variants.map((variant) => {
              const selected = variant.id === selectedVariant?.id;

              return (
                <button
                  key={variant.id}
                  type="button"
                  role="radio"
                  aria-checked={selected}
                  disabled={!variant.inStock}
                  onClick={() => selectVariant(variant.id)}
                  className={cn(
                    "flex min-w-0 flex-col items-start rounded-2xl border px-3.5 py-2.5 text-left transition-all",
                    selected
                      ? "border-forest bg-forest text-cream shadow-sm"
                      : "border-border/80 bg-card text-forest-deep hover:border-forest/40",
                    !variant.inStock &&
                      "cursor-not-allowed border-border/50 opacity-45",
                  )}
                >
                  <span className="max-w-full truncate text-[12px] font-semibold">
                    {variant.name}
                  </span>
                  <span
                    className={cn(
                      "mt-0.5 text-[10.5px] font-medium",
                      selected ? "text-cream/75" : "text-muted-foreground",
                    )}
                  >
                    {variant.inStock
                      ? formatPrice(variant.price, locale)
                      : t("outOfStock")}
                  </span>
                </button>
              );
            })}
          </div>
        </div>
      ) : null}

      <div className="mt-7">
        <div className="flex flex-wrap items-center gap-3">
          <span className="text-xs font-semibold uppercase tracking-[0.14em] text-muted-foreground">
            {t("quantity")}
          </span>
          <QuantityStepper
            value={quantity}
            onChange={(next) =>
              setQuantity(Math.min(maxQuantity, Math.max(1, next)))
            }
            max={maxQuantity}
          />
          <span
            className={cn(
              "ml-auto inline-flex items-center gap-1.5 rounded-full px-2.5 py-1 text-[11px] font-semibold",
              inStock
                ? "bg-forest/8 text-forest"
                : "bg-clay/10 text-clay",
            )}
          >
            <span
              className={cn(
                "size-1.5 rounded-full",
                inStock ? "bg-emerald-600" : "bg-clay",
              )}
            />
            {inStock ? t("inStock") : t("outOfStock")}
          </span>
        </div>

        <div className="mt-4 flex flex-col gap-2 sm:flex-row">
          <Button
            type="button"
            size="lg"
            onClick={handleAdd}
            disabled={!inStock}
            className={cn(
              "h-12 flex-1 rounded-full bg-forest px-5 text-sm font-semibold text-cream hover:bg-forest-deep",
              !inStock && "cursor-not-allowed opacity-50",
            )}
          >
            {added ? (
              <Check className="size-4" strokeWidth={2.2} />
            ) : (
              <ShoppingBag className="size-4" strokeWidth={1.9} />
            )}
            {added ? t("added") : t("addToCart")}
          </Button>

          <Button
            type="button"
            size="lg"
            variant="outline"
            onClick={handleBuyNow}
            disabled={!inStock}
            className={cn(
              "h-12 flex-1 rounded-full border-forest/20 bg-transparent px-5 text-sm font-semibold text-forest-deep hover:bg-forest/5",
              !inStock && "cursor-not-allowed opacity-50",
            )}
          >
            {t("buyNow")}
            <ArrowRight className="size-4" strokeWidth={2} />
          </Button>
        </div>
      </div>
    </div>
  );
}
