import { ArrowRight, ChevronRight, PackageSearch, Search } from "lucide-react";
import type { Metadata } from "next";
import { useTranslations } from "next-intl";
import { getLocale, getTranslations } from "next-intl/server";
import { Suspense } from "react";

import { ProductCard } from "@/components/product-card";
import { Link } from "@/i18n/navigation";
import { categories, products, type Locale } from "@/lib/catalog";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

type ShopPageProps = {
  params: Promise<{ locale: string }>;
  searchParams: Promise<{ [key: string]: string | string[] | undefined }>;
};

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Shop");

  return {
    title: t("eyebrow"),
    description: t("subtitle"),
  };
}

function ShopHero() {
  const t = useTranslations("Shop");
  const navT = useTranslations("Nav");

  return (
    <section className="border-b border-border/60 bg-cream/40">
      <div className={cn(container, "py-8 sm:py-11")}>
        <nav
          aria-label="Breadcrumb"
          className="flex items-center gap-1.5 text-[11px] font-medium text-muted-foreground"
        >
          <Link href="/" className="transition-colors hover:text-forest">
            {navT("home")}
          </Link>
          <ChevronRight className="size-3 text-muted-foreground/50" />
          <span className="text-forest">{navT("shop")}</span>
        </nav>

        <p className="mt-5 flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay sm:text-[10px]">
          <span className="h-px w-5 bg-clay/60" />
          {t("eyebrow")}
        </p>
        <h1 className="mt-2.5 max-w-2xl font-display text-[1.9rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.4rem] lg:text-[2.65rem]">
          {t("title")}
        </h1>
        <p className="mt-2.5 max-w-xl text-[13px] leading-6 text-muted-foreground sm:text-sm">
          {t("subtitle")}
        </p>
      </div>
    </section>
  );
}

function shopHref(query: string, category?: string) {
  const params = new URLSearchParams();

  if (query) {
    params.set("q", query);
  }
  if (category) {
    params.set("category", category);
  }

  const search = params.toString();
  return search ? `/shop?${search}` : "/shop";
}

async function ShopContent({
  searchParams,
}: {
  searchParams: ShopPageProps["searchParams"];
}) {
  const t = await getTranslations("Shop");
  const locale = (await getLocale()) as Locale;
  const params = await searchParams;

  const query = typeof params.q === "string" ? params.q.trim() : "";
  const categoryParam =
    typeof params.category === "string" ? params.category : "";
  const activeCategory = categories.find(
    (category) => category.slug === categoryParam,
  );

  const filtered = products.filter((product) => {
    if (activeCategory && product.category !== activeCategory.slug) {
      return false;
    }

    if (!query) {
      return true;
    }

    const needle = query.toLowerCase();
    const haystack = [
      product.name.bn,
      product.name.en,
      product.shortDescription.bn,
      product.shortDescription.en,
      product.packLabel,
    ]
      .join(" ")
      .toLowerCase();

    return haystack.includes(needle);
  });

  return (
    <div>
      <div className="flex flex-col gap-5 border-b border-border/60 pb-5">
        <div className="flex flex-col gap-3 lg:flex-row lg:items-center lg:justify-between">
          <form
            action={`/${locale}/shop`}
            method="GET"
            role="search"
            className="flex w-full max-w-md items-center gap-2 rounded-full border border-border/80 bg-card/80 py-1 pl-4 pr-1 shadow-xs"
          >
            <Search className="size-4 shrink-0 text-muted-foreground" />
            <label htmlFor="shop-search" className="sr-only">
              {t("searchPlaceholder")}
            </label>
            <input
              id="shop-search"
              name="q"
              type="search"
              defaultValue={query}
              placeholder={t("searchPlaceholder")}
              className="h-9 min-w-0 flex-1 bg-transparent text-sm outline-none placeholder:text-muted-foreground/80"
            />
            {activeCategory ? (
              <input
                type="hidden"
                name="category"
                value={activeCategory.slug}
              />
            ) : null}
            <button
              type="submit"
              className="flex h-9 shrink-0 items-center gap-1.5 rounded-full bg-forest px-4 text-xs font-semibold text-cream transition-colors hover:bg-forest-deep"
            >
              {t("searchButton")}
              <ArrowRight className="size-3.5" strokeWidth={2} />
            </button>
          </form>

          <p className="text-[11px] font-medium text-muted-foreground">
            {t("results", { count: filtered.length })}
            {query ? ` · ${t("forQuery", { query })}` : ""}
          </p>
        </div>

        <div className="flex flex-wrap gap-2">
          <Link
            href={shopHref(query)}
            className={cn(
              "rounded-full border px-3.5 py-1.5 text-[11px] font-semibold transition-colors",
              !activeCategory
                ? "border-forest bg-forest text-cream"
                : "border-border/80 bg-card/70 text-forest/70 hover:border-forest/30 hover:text-forest",
            )}
          >
            {t("all")}
          </Link>

          {categories.map((category) => {
            const active = activeCategory?.slug === category.slug;

            return (
              <Link
                key={category.slug}
                href={shopHref(query, category.slug)}
                className={cn(
                  "rounded-full border px-3.5 py-1.5 text-[11px] font-semibold transition-colors",
                  active
                    ? "border-forest bg-forest text-cream"
                    : "border-border/80 bg-card/70 text-forest/70 hover:border-forest/30 hover:text-forest",
                )}
              >
                {category.name[locale]}
              </Link>
            );
          })}
        </div>
      </div>

      {filtered.length === 0 ? (
        <div className="mt-12 rounded-[2rem] border border-dashed border-forest/20 bg-card/60 px-6 py-16 text-center">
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
            className="mt-5 inline-flex h-10 items-center gap-1.5 rounded-full bg-forest px-5 text-xs font-semibold text-cream transition-colors hover:bg-forest-deep"
          >
            {t("clearFilters")}
            <ArrowRight className="size-3.5" />
          </Link>
        </div>
      ) : (
        <div className="mt-8 grid grid-cols-2 gap-3 gap-y-6 md:grid-cols-3 md:gap-4 lg:grid-cols-4">
          {filtered.map((product) => (
            <ProductCard key={product.slug} product={product} />
          ))}
        </div>
      )}
    </div>
  );
}

function ShopLoading() {
  return (
    <div aria-busy="true" className="animate-pulse">
      <div className="flex flex-col gap-4 lg:flex-row lg:items-center lg:justify-between">
        <div className="h-11 w-full max-w-md rounded-full bg-muted" />
        <div className="h-4 w-28 rounded bg-muted" />
      </div>
      <div className="mt-4 flex gap-2">
        {Array.from({ length: 4 }).map((_, index) => (
          <div key={index} className="h-7 w-24 rounded-full bg-muted" />
        ))}
      </div>
      <div className="mt-8 grid grid-cols-2 gap-3 gap-y-6 md:grid-cols-3 md:gap-4 lg:grid-cols-4">
        {Array.from({ length: 8 }).map((_, index) => (
          <div
            key={index}
            className="space-y-3 rounded-[1.35rem] border border-border/60 bg-card p-3"
          >
            <div className="aspect-[4/5] rounded-[1.05rem] bg-muted" />
            <div className="h-3 w-20 rounded bg-muted" />
            <div className="h-4 w-40 rounded bg-muted" />
            <div className="h-3 w-24 rounded bg-muted" />
          </div>
        ))}
      </div>
    </div>
  );
}

export default function ShopPage({ searchParams }: ShopPageProps) {
  return (
    <div>
      <ShopHero />
      <div className={cn(container, "py-8 sm:py-10")}>
        <Suspense fallback={<ShopLoading />}>
          <ShopContent searchParams={searchParams} />
        </Suspense>
      </div>
    </div>
  );
}
