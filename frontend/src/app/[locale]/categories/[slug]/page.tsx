import { ArrowRight, ChevronRight, PackageSearch } from "lucide-react";
import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { getLocale, getTranslations } from "next-intl/server";
import { Suspense } from "react";

import { categoryIconMap } from "@/components/category-cards";
import { NewsletterSection } from "@/components/home/newsletter-section";
import { PageHero } from "@/components/page-hero";
import { ProductCard } from "@/components/product-card";
import { Link } from "@/i18n/navigation";
import {
  getStoreCategories,
  getStoreCategory,
  getStoreProducts,
} from "@/lib/catalog-api";
import { categories, type Locale } from "@/lib/catalog";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

type CategoryPageProps = {
  params: Promise<{ locale: string; slug: string }>;
};

export function generateStaticParams() {
  return categories.map((category) => ({ slug: category.slug }));
}

export async function generateMetadata({
  params,
}: CategoryPageProps): Promise<Metadata> {
  const { slug } = await params;
  const category = await getStoreCategory(slug);
  const locale = (await getLocale()) as Locale;

  if (!category) {
    return { title: "Category not found" };
  }

  return {
    title: category.name[locale],
    description: category.description[locale],
  };
}

async function CategoryContent({ params }: CategoryPageProps) {
  const { slug } = await params;
  const category = await getStoreCategory(slug);
  const locale = (await getLocale()) as Locale;

  if (!category) {
    notFound();
  }

  const t = await getTranslations("CategoryPage");
  const categoriesT = await getTranslations("Categories");
  const navT = await getTranslations("Nav");

  const items = await getStoreProducts({ category: category.slug, limit: 100 });
  const allProducts = await getStoreProducts({ limit: 100 });
  const allCategories = await getStoreCategories();
  const suggestions = allProducts
    .filter((product) => product.category !== category.slug)
    .slice(0, 4);
  const Icon = categoryIconMap[category.icon] ?? categoryIconMap.wellness;
  const otherCategories = allCategories.filter(
    (item) => item.slug !== category.slug,
  );

  return (
    <>
      <PageHero
        className={cn("bg-gradient-to-br", category.gradient)}
        eyebrow={categoriesT("eyebrow")}
        title={category.name[locale]}
        description={category.description[locale]}
        crumbs={[
          { label: navT("home"), href: "/" },
          { label: navT("categories"), href: "/categories" },
          { label: category.name[locale] },
        ]}
        action={
          <div className="flex items-center gap-3 rounded-2xl border border-white/60 bg-white/50 px-4 py-2.5 shadow-xs backdrop-blur-sm">
            <span className="flex size-9 items-center justify-center rounded-full bg-forest text-cream">
              <Icon className="size-4" strokeWidth={1.7} />
            </span>
            <div>
              <p className="text-[9px] font-bold uppercase tracking-[0.14em] text-forest/45">
                {categoriesT("productCount", { count: items.length })}
              </p>
              <p className="mt-0.5 text-[11px] font-semibold text-forest-deep">
                Pink Aura Wellness
              </p>
            </div>
          </div>
        }
      />

      <section className={container}>
        <div className="py-10 sm:py-14">
          {items.length > 0 ? (
            <div className="grid grid-cols-2 gap-3 gap-y-6 md:grid-cols-4 md:gap-4">
              {items.map((product) => (
                <ProductCard key={product.slug} product={product} />
              ))}
            </div>
          ) : (
            <div className="rounded-[2rem] border border-dashed border-forest/20 bg-card/60 px-6 py-16 text-center">
              <span className="mx-auto flex size-14 items-center justify-center rounded-full bg-forest/8 text-forest">
                <PackageSearch className="size-6" strokeWidth={1.6} />
              </span>
              <h2 className="mt-4 font-display text-2xl font-semibold text-forest-deep">
                {t("emptyTitle")}
              </h2>
              <p className="mx-auto mt-2 max-w-md text-sm leading-6 text-muted-foreground">
                {t("emptyDescription")}
              </p>
              <Link
                href="/shop"
                className="mt-5 inline-flex h-10 items-center gap-1.5 rounded-full bg-forest px-5 text-xs font-semibold text-cream"
              >
                {navT("shop")}
                <ArrowRight className="size-3.5" />
              </Link>
            </div>
          )}

          {suggestions.length > 0 ? (
            <section className="mt-12">
              <h2 className="font-display text-xl font-semibold text-forest-deep">
                {t("relatedTitle")}
              </h2>
              <div className="mt-4 grid grid-cols-2 gap-3 gap-y-6 md:grid-cols-4 md:gap-4">
                {suggestions.map((product) => (
                  <ProductCard key={product.slug} product={product} />
                ))}
              </div>
            </section>
          ) : null}

          <div className="mt-12 border-t border-border/70 pt-7">
            <div className="flex flex-wrap items-center justify-between gap-3">
              <p className="text-[10px] font-bold uppercase tracking-[0.16em] text-muted-foreground">
                {t("allCategories")}
              </p>
              <Link
                href="/categories"
                className="inline-flex items-center gap-1 text-[11px] font-semibold text-forest transition-colors hover:text-clay"
              >
                {t("exploreMore")}
                <ChevronRight className="size-3.5" />
              </Link>
            </div>
            <div className="mt-4 flex flex-wrap gap-2">
              {otherCategories.map((item) => (
                <Link
                  key={item.slug}
                  href={`/categories/${item.slug}`}
                  className="rounded-full border border-border/80 bg-card px-3.5 py-1.5 text-[11px] font-semibold text-forest/70 transition-colors hover:border-forest/30 hover:text-forest"
                >
                  {item.name[locale]}
                </Link>
              ))}
            </div>
          </div>
        </div>
      </section>

      <NewsletterSection />
    </>
  );
}

function CategorySkeleton() {
  return (
    <div aria-busy="true" className="animate-pulse">
      <div className="border-b border-border/60 bg-cream/40">
        <div className={cn(container, "py-8 sm:py-11")}>
          <div className="h-3 w-40 rounded bg-muted" />
          <div className="mt-6 h-3 w-16 rounded bg-muted" />
          <div className="mt-3 h-9 w-52 rounded bg-muted" />
          <div className="mt-3 h-4 w-72 max-w-full rounded bg-muted" />
        </div>
      </div>
      <div className={container}>
        <div className="grid grid-cols-2 gap-3 gap-y-6 py-10 md:grid-cols-4 md:gap-4">
          {Array.from({ length: 8 }).map((_, index) => (
            <div
              key={index}
              className="space-y-3 rounded-[1.35rem] border border-border/60 bg-card p-3"
            >
              <div className="aspect-[4/5] rounded-[1.05rem] bg-muted" />
              <div className="h-3 w-20 rounded bg-muted" />
              <div className="h-4 w-40 rounded bg-muted" />
            </div>
          ))}
        </div>
      </div>
    </div>
  );
}

export default function CategoryPage({ params }: CategoryPageProps) {
  return (
    <Suspense fallback={<CategorySkeleton />}>
      <CategoryContent params={params} />
    </Suspense>
  );
}
