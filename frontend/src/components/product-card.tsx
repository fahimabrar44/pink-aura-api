import { Star } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { AddToCartButton } from "@/components/add-to-cart-button";
import { ProductMedia } from "@/components/product-media";
import { Link } from "@/i18n/navigation";
import type { Locale, Product } from "@/lib/catalog";
import {
  discountPercent,
  formatNumber,
  formatPrice,
  formatRating,
} from "@/lib/format";
import { cn } from "@/lib/utils";

const categoryNameKey = {
  supplements: "items.supplements.name",
  skincare: "items.skincare.name",
  haircare: "items.haircare.name",
  wellness: "items.wellness.name",
} as const;

const badgeKey = {
  bestseller: "badgeBestseller",
  new: "badgeNew",
} as const;

export function ProductCard({
  product,
  className,
}: {
  product: Product;
  className?: string;
}) {
  const t = useTranslations("Products");
  const categoryT = useTranslations("Categories");
  const locale = useLocale() as Locale;
  const discount = discountPercent(product.price, product.compareAtPrice);
  const categoryKey =
    categoryNameKey[product.category as keyof typeof categoryNameKey];
  const categoryLabel =
    product.categoryName?.[locale] ??
    (categoryKey ? categoryT(categoryKey) : product.category);

  return (
    <article
      className={cn(
        "group relative flex h-full flex-col rounded-[1.35rem] border border-border/60 bg-card p-2.5 shadow-xs transition-all duration-300 hover:-translate-y-1 hover:border-forest/15 hover:shadow-[0_20px_45px_-28px_rgba(85,24,42,0.4)] sm:p-3",
        className,
      )}
    >
      <Link
        href={`/product/${product.slug}`}
        aria-label={product.name[locale]}
        className="relative block overflow-hidden rounded-[1.05rem]"
      >
        <ProductMedia
          src={product.imageUrl}
          alt={product.name[locale]}
          kind={product.kind}
          tone={product.tone}
          label={product.packLabel}
          className="aspect-[4/5] w-full transition-transform duration-500 ease-out group-hover:scale-[1.02]"
        />

        {product.badge ? (
          <span className="absolute left-2.5 top-2.5 rounded-full bg-cream/90 px-2 py-0.5 text-[8px] font-bold uppercase tracking-[0.12em] text-forest shadow-xs backdrop-blur-sm">
            {t(badgeKey[product.badge])}
          </span>
        ) : null}

        {discount !== null ? (
          <span className="absolute right-2.5 top-2.5 rounded-full bg-clay/95 px-1.5 py-0.5 text-[8px] font-bold text-cream shadow-xs">
            −{formatNumber(discount, locale)}%
          </span>
        ) : null}
      </Link>

      <div className="mt-3 flex flex-1 flex-col px-0.5 pb-0.5">
        <div className="flex items-center justify-between gap-2">
          <span className="truncate text-[9px] font-bold uppercase tracking-[0.13em] text-muted-foreground">
            {categoryLabel}
          </span>
          <span className="flex shrink-0 items-center gap-1 text-[10px] font-semibold text-forest/70">
            <Star className="size-3 fill-gold text-gold" />
            {formatRating(product.rating, locale)}
            <span className="font-normal text-muted-foreground">
              ({formatNumber(product.reviewCount, locale)})
            </span>
          </span>
        </div>

        <h3 className="mt-1.5 min-h-[2.45rem] font-display text-[1rem] font-semibold leading-[1.3] text-forest-deep sm:text-[1.08rem]">
          <Link
            href={`/product/${product.slug}`}
            className="line-clamp-2 transition-colors hover:text-forest"
          >
            {product.name[locale]}
          </Link>
        </h3>

        <p className="mt-1 text-[10.5px] font-medium text-muted-foreground/80">
          {product.size[locale]}
        </p>

        <div className="mt-auto flex items-end justify-between gap-2 pt-3">
          <div className="min-w-0">
            <div className="flex flex-wrap items-baseline gap-x-1.5">
              <span className="text-[14px] font-bold text-forest-deep sm:text-[15px]">
                {formatPrice(product.price, locale)}
              </span>
              {product.compareAtPrice ? (
                <span className="text-[9.5px] text-muted-foreground line-through">
                  {formatPrice(product.compareAtPrice, locale)}
                </span>
              ) : null}
            </div>
          </div>
          <AddToCartButton product={product} compact />
        </div>
      </div>
    </article>
  );
}
