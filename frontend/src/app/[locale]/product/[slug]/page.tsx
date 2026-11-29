import {
  Banknote,
  Check,
  ChevronRight,
  RotateCcw,
  ShieldCheck,
  Star,
  Truck,
} from "lucide-react";
import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { useLocale, useTranslations } from "next-intl";
import { getLocale, getTranslations } from "next-intl/server";
import { Suspense } from "react";

import { ProductCard } from "@/components/product-card";
import { ProductPurchase } from "@/components/product-purchase";
import { ProductVisual } from "@/components/product-visual";
import { SectionHeading } from "@/components/section-heading";
import { Link } from "@/i18n/navigation";
import {
  getRelatedProducts,
  products,
  type Locale,
  type Product,
} from "@/lib/catalog";
import { getStoreCategory, getStoreProduct } from "@/lib/catalog-api";
import { discountPercent, formatPrice, formatRating } from "@/lib/format";
import { container } from "@/lib/styles";

type ProductPageProps = {
  params: Promise<{ locale: string; slug: string }>;
};

const badgeKey = {
  bestseller: "badgeBestseller",
  new: "badgeNew",
} as const;

export function generateStaticParams() {
  return products.map((product) => ({ slug: product.slug }));
}

export async function generateMetadata({
  params,
}: ProductPageProps): Promise<Metadata> {
  const { slug } = await params;
  const product = await getStoreProduct(slug);

  if (!product) {
    return { title: "Product not found" };
  }

  const locale = (await getLocale()) as Locale;
  const name = product.name[locale];
  const description = product.shortDescription[locale];

  return {
    title: name,
    description,
    openGraph: {
      type: "website",
      title: name,
      description,
    },
  };
}

function RatingRow({ product }: { product: Product }) {
  const t = useTranslations("Product");
  const locale = useLocale();

  return (
    <div className="mt-3 flex flex-wrap items-center gap-2">
      <span className="flex items-center gap-0.5 text-gold">
        {Array.from({ length: 5 }).map((_, index) => (
          <Star key={index} className="size-3.5 fill-gold" />
        ))}
      </span>
      <span className="text-xs font-bold text-forest">
        {formatRating(product.rating, locale as Locale)}
      </span>
      <span className="text-[11px] text-muted-foreground">
        · {t("reviews", { count: product.reviewCount })}
      </span>
    </div>
  );
}

async function ProductContent({ params }: ProductPageProps) {
  const { slug } = await params;
  const product = await getStoreProduct(slug);

  if (!product) {
    notFound();
  }

  const locale = (await getLocale()) as Locale;
  const t = await getTranslations("Product");
  const productT = await getTranslations("Products");
  const heroT = await getTranslations("Hero");
  const category = await getStoreCategory(product.category);
  const categoryName =
    product.categoryName?.[locale] ??
    category?.name[locale] ??
    product.category;
  const discount = discountPercent(product.price, product.compareAtPrice);
  const related = getRelatedProducts(product, 3);

  const trustItems = [
    { icon: Banknote, label: t("codNote") },
    { icon: Truck, label: t("deliveryNote") },
    { icon: RotateCcw, label: t("returnNote") },
  ];

  return (
    <div className={container}>
      <div className="py-8 sm:py-12">
        <nav
          aria-label="Breadcrumb"
          className="flex flex-wrap items-center gap-1.5 text-[11px] font-medium text-muted-foreground"
        >
          <Link href="/" className="transition-colors hover:text-forest">
            {t("breadcrumbHome")}
          </Link>
          <ChevronRight className="size-3 text-muted-foreground/50" />
          <Link href="/shop" className="transition-colors hover:text-forest">
            {t("breadcrumbShop")}
          </Link>
          {category ? (
            <>
              <ChevronRight className="size-3 text-muted-foreground/50" />
              <Link
                href={`/categories/${product.category}`}
                className="transition-colors hover:text-forest"
              >
                {categoryName}
              </Link>
            </>
          ) : null}
          <ChevronRight className="size-3 text-muted-foreground/50" />
          <span className="max-w-[16rem] truncate text-forest">
            {product.name[locale]}
          </span>
        </nav>

        <div className="mt-6 grid gap-8 md:grid-cols-[1.02fr_0.98fr] md:items-start md:gap-10 lg:gap-14">
          <div className="md:sticky md:top-28">
            <div className="relative overflow-hidden rounded-[2rem] border border-border/60 bg-card p-3 shadow-xs sm:p-4">
              <ProductVisual
                kind={product.kind}
                tone={product.tone}
                label={product.packLabel}
                className="aspect-square w-full rounded-[1.5rem]"
              />
              <span className="absolute left-6 top-6 inline-flex items-center gap-1.5 rounded-full bg-cream/90 px-2.5 py-1 text-[9px] font-bold uppercase tracking-[0.12em] text-forest shadow-sm backdrop-blur">
                <ShieldCheck className="size-3" strokeWidth={2} />
                {heroT("badgeAuthentic")}
              </span>
            </div>

            <div className="mt-3 grid grid-cols-3 gap-2">
              {trustItems.map((item) => (
                <div
                  key={item.label}
                  className="flex flex-col items-center gap-1.5 rounded-2xl border border-border/60 bg-card/60 px-2 py-3 text-center"
                >
                  <item.icon
                    className="size-4 text-forest"
                    strokeWidth={1.7}
                  />
                  <span className="text-[9px] font-medium leading-3.5 text-muted-foreground">
                    {item.label}
                  </span>
                </div>
              ))}
            </div>
          </div>

          <div>
            <div className="flex flex-wrap items-center gap-2">
              {category ? (
                <Link
                  href={`/categories/${product.category}`}
                  className="rounded-full bg-forest/8 px-3 py-1 text-[10px] font-bold uppercase tracking-[0.12em] text-forest transition-colors hover:bg-forest/15"
                >
                  {categoryName}
                </Link>
              ) : null}
              {product.badge ? (
                <span className="rounded-full bg-clay/10 px-3 py-1 text-[10px] font-bold uppercase tracking-[0.12em] text-clay">
                  {productT(badgeKey[product.badge])}
                </span>
              ) : null}
            </div>

            <h1 className="mt-4 font-display text-[2rem] font-semibold leading-[1.18] tracking-[-0.01em] text-forest-deep sm:text-4xl lg:text-[2.6rem]">
              {product.name[locale]}
            </h1>

            <RatingRow product={product} />

            <p className="mt-4 max-w-xl text-sm leading-7 text-muted-foreground sm:text-[15px]">
              {product.shortDescription[locale]}
            </p>

            <div className="mt-5 flex flex-wrap items-baseline gap-x-3 gap-y-1">
              <span className="text-2xl font-bold text-forest-deep sm:text-3xl">
                {formatPrice(product.price, locale)}
              </span>
              {product.compareAtPrice ? (
                <span className="text-sm text-muted-foreground line-through">
                  {formatPrice(product.compareAtPrice, locale)}
                </span>
              ) : null}
              {discount !== null ? (
                <span className="rounded-full bg-clay px-2 py-0.5 text-[10px] font-bold text-cream">
                  -{discount}%
                </span>
              ) : null}
            </div>
            <p className="mt-1 text-[11px] text-muted-foreground">
              {product.size[locale]}
            </p>

            <ProductPurchase product={product} />

            <div className="mt-7 border-t border-border/70 pt-6">
              <h2 className="font-display text-xl font-semibold text-forest-deep">
                {t("detailsTitle")}
              </h2>
              <p className="mt-2 text-sm leading-7 text-muted-foreground">
                {product.description[locale]}
              </p>
            </div>

            <div className="mt-6">
              <h2 className="font-display text-xl font-semibold text-forest-deep">
                {t("highlightsTitle")}
              </h2>
              <ul className="mt-3 grid gap-2.5 sm:grid-cols-2">
                {product.highlights[locale].map((highlight) => (
                  <li
                    key={highlight}
                    className="flex items-start gap-2 text-[13px] leading-5 text-foreground/75"
                  >
                    <span className="mt-0.5 flex size-4 shrink-0 items-center justify-center rounded-full bg-forest/10 text-forest">
                      <Check className="size-2.5" strokeWidth={2.6} />
                    </span>
                    {highlight}
                  </li>
                ))}
              </ul>
            </div>

          </div>
        </div>

        {related.length > 0 ? (
          <section className="mt-16 border-t border-border/70 pt-10 sm:mt-20">
            <SectionHeading
              eyebrow={categoryName ?? productT("eyebrow")}
              title={t("relatedTitle")}
            />
            <div className="mt-7 grid grid-cols-2 gap-3 gap-y-6 md:grid-cols-3 md:gap-4">
              {related.map((item) => (
                <ProductCard key={item.slug} product={item} />
              ))}
            </div>
          </section>
        ) : null}
      </div>
    </div>
  );
}

function ProductSkeleton() {
  return (
    <div className={container}>
      <div aria-busy="true" className="animate-pulse py-8 sm:py-12">
        <div className="h-3 w-56 max-w-full rounded bg-muted" />
        <div className="mt-6 grid gap-8 md:grid-cols-2 md:gap-10">
          <div>
            <div className="aspect-square rounded-[2rem] bg-muted" />
            <div className="mt-3 grid grid-cols-3 gap-2">
              {Array.from({ length: 3 }).map((_, index) => (
                <div key={index} className="h-16 rounded-2xl bg-muted" />
              ))}
            </div>
          </div>
          <div className="space-y-4">
            <div className="h-5 w-24 rounded bg-muted" />
            <div className="h-10 w-3/4 rounded bg-muted" />
            <div className="h-4 w-40 rounded bg-muted" />
            <div className="h-20 w-full rounded bg-muted" />
            <div className="h-12 w-full rounded-full bg-muted" />
            <div className="h-24 w-full rounded bg-muted" />
          </div>
        </div>
      </div>
    </div>
  );
}

export default function ProductPage({ params }: ProductPageProps) {
  return (
    <Suspense fallback={<ProductSkeleton />}>
      <ProductContent params={params} />
    </Suspense>
  );
}
