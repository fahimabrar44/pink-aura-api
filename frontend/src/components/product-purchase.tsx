"use client";

import { ArrowRight, Check, ShoppingBag } from "lucide-react";
import { useTranslations } from "next-intl";
import { useEffect, useRef, useState } from "react";

import { useCart } from "@/components/cart/cart-store";
import { QuantityStepper } from "@/components/quantity-stepper";
import { Button } from "@/components/ui/button";
import { useRouter } from "@/i18n/navigation";
import type { Product } from "@/lib/catalog";
import { cn } from "@/lib/utils";

export function ProductPurchase({ product }: { product: Product }) {
  const t = useTranslations("Product");
  const { add } = useCart();
  const router = useRouter();
  const [quantity, setQuantity] = useState(1);
  const [added, setAdded] = useState(false);
  const timeout = useRef<ReturnType<typeof setTimeout> | null>(null);

  useEffect(() => {
    return () => {
      if (timeout.current !== null) {
        clearTimeout(timeout.current);
      }
    };
  }, []);

  function handleAdd() {
    add(product, quantity);
    setAdded(true);

    if (timeout.current !== null) {
      clearTimeout(timeout.current);
    }

    timeout.current = setTimeout(() => setAdded(false), 1800);
  }

  function handleBuyNow() {
    add(product, quantity);
    router.push("/cart");
  }

  return (
    <div className="mt-7">
      <div className="flex flex-wrap items-center gap-3">
        <span className="text-xs font-semibold uppercase tracking-[0.14em] text-muted-foreground">
          {t("quantity")}
        </span>
        <QuantityStepper
          value={quantity}
          onChange={(next) => setQuantity(Math.min(20, Math.max(1, next)))}
        />
        <span className="ml-auto inline-flex items-center gap-1.5 rounded-full bg-forest/8 px-2.5 py-1 text-[11px] font-semibold text-forest">
          <span className="size-1.5 rounded-full bg-emerald-600" />
          {t("inStock")}
        </span>
      </div>

      <div className="mt-4 flex flex-col gap-2 sm:flex-row">
        <Button
          type="button"
          size="lg"
          onClick={handleAdd}
          className={cn(
            "h-12 flex-1 rounded-full bg-forest px-5 text-sm font-semibold text-cream hover:bg-forest-deep",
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
          className="h-12 flex-1 rounded-full border-forest/20 bg-transparent px-5 text-sm font-semibold text-forest-deep hover:bg-forest/5"
        >
          {t("buyNow")}
          <ArrowRight className="size-4" strokeWidth={2} />
        </Button>
      </div>
    </div>
  );
}
