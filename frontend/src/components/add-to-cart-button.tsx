"use client";

import { Check, Plus, ShoppingBag } from "lucide-react";
import { useTranslations } from "next-intl";
import { useEffect, useRef, useState } from "react";

import { useCart } from "@/components/cart/cart-store";
import { Button } from "@/components/ui/button";
import type { Product } from "@/lib/catalog";
import { cn } from "@/lib/utils";

export function AddToCartButton({
  product,
  quantity = 1,
  compact = false,
  className,
}: {
  product: Product;
  quantity?: number;
  compact?: boolean;
  className?: string;
}) {
  const t = useTranslations("Products");
  const { add } = useCart();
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

  if (compact) {
    return (
      <Button
        type="button"
        size="icon"
        variant="secondary"
        onClick={handleAdd}
        aria-label={added ? t("added") : t("addToCart")}
        className={cn(
          "size-10 rounded-full bg-forest text-cream transition-colors hover:bg-forest-deep sm:size-9",
          className,
        )}
      >
        {added ? (
          <Check className="size-4" strokeWidth={2.2} />
        ) : (
          <Plus className="size-4" strokeWidth={2.2} />
        )}
      </Button>
    );
  }

  return (
    <Button
      type="button"
      size="lg"
      onClick={handleAdd}
      className={cn(
        "h-11 rounded-full bg-forest px-5 text-sm font-semibold text-cream hover:bg-forest-deep",
        className,
      )}
    >
      {added ? (
        <Check className="size-4" strokeWidth={2.2} />
      ) : (
        <ShoppingBag className="size-4" strokeWidth={1.9} />
      )}
      {added ? t("added") : t("addToCart")}
    </Button>
  );
}
