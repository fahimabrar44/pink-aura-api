import {
  categories,
  products as localProducts,
  type Category,
  type Product,
  type ProductBadge,
  type ProductKind,
  type ProductTone,
} from "@/lib/catalog";

import { cacheLife, cacheTag } from "next/cache";

type ApiLocalized = {
  bn?: string;
  en?: string;
};

type ApiVariant = {
  id: string;
  name: string;
  sku: string;
  price: number;
  compare_at_price: number | null;
  stock_available: number;
  in_stock: boolean;
  is_active: boolean;
};

type ApiProduct = {
  id?: string;
  slug: string;
  name: ApiLocalized;
  short_description: ApiLocalized;
  description?: ApiLocalized;
  size?: ApiLocalized;
  category: {
    slug: string;
    name: ApiLocalized;
  };
  price: number;
  compare_at_price: number | null;
  rating: number;
  review_count: number;
  is_featured: boolean;
  badge: string | null;
  tone: string | null;
  kind: string | null;
  pack_label: string | null;
  highlights?: { bn?: string[]; en?: string[] };
  stock_available: number;
  in_stock: boolean;
  image_url?: string | null;
  images?: Array<{
    url?: string;
    alt_text?: string;
    is_primary?: boolean;
    sort_order?: number;
  }>;
  variants?: ApiVariant[];
};

type ApiCategory = {
  slug: string;
  name: ApiLocalized;
  description: ApiLocalized;
  image_url: string | null;
  sort_order: number;
  product_count: number;
};

const tones: ProductTone[] = ["sage", "rose", "amber", "sky", "lavender"];
const kinds: ProductKind[] = ["bottle", "jar", "tube", "pouch", "dropper"];

function localeValue(value: ApiLocalized | undefined, fallback = ""): string {
  return value?.bn || value?.en || fallback;
}

function mapProduct(product: ApiProduct): Product {
  const category = product.category?.slug ?? "wellness";
  const tone = tones.includes(product.tone as ProductTone)
    ? (product.tone as ProductTone)
    : "sage";
  const kind = kinds.includes(product.kind as ProductKind)
    ? (product.kind as ProductKind)
    : "bottle";
  const badge =
    product.badge === "bestseller" || product.badge === "new"
      ? (product.badge as ProductBadge)
      : undefined;
  const primaryImage =
    product.images?.find((image) => image.is_primary) ?? product.images?.[0];

  return {
    slug: product.slug,
    category,
    categoryName: {
      bn: localeValue(product.category?.name, product.category?.slug ?? category),
      en:
        product.category?.name?.en ||
        product.category?.name?.bn ||
        product.category?.slug ||
        category,
    },
    name: {
      bn: localeValue(product.name, product.slug),
      en: product.name?.en || product.name?.bn || product.slug,
    },
    shortDescription: {
      bn: localeValue(product.short_description),
      en: product.short_description?.en || product.short_description?.bn || "",
    },
    description: {
      bn: localeValue(product.description ?? product.short_description),
      en:
        product.description?.en ||
        product.description?.bn ||
        product.short_description?.en ||
        "",
    },
    size: {
      bn: localeValue(product.size ?? { bn: product.pack_label ?? "" }),
      en: product.size?.en || product.size?.bn || product.pack_label || "",
    },
    packLabel: product.pack_label || product.name?.en || product.slug,
    imageUrl: product.image_url ?? primaryImage?.url ?? undefined,
    price: product.price,
    compareAtPrice: product.compare_at_price ?? undefined,
    rating: Number(product.rating) || 0,
    reviewCount: product.review_count || 0,
    highlights: {
      bn: product.highlights?.bn ?? [],
      en: product.highlights?.en ?? [],
    },
    badge,
    tone,
    kind,
    featured: product.is_featured,
    variants: product.variants
      ?.filter((variant) => variant.is_active)
      .map((variant) => ({
        id: variant.id,
        name: variant.name,
        sku: variant.sku,
        price: Number(variant.price) || 0,
        compareAtPrice: variant.compare_at_price ?? undefined,
        stockAvailable: Number(variant.stock_available) || 0,
        inStock: Boolean(variant.in_stock),
      })),
  };
}

function apiBase() {
  const configured =
    process.env.API_INTERNAL_URL ??
    process.env.NEXT_PUBLIC_API_BASE_URL ??
    "";

  if (!configured || configured.startsWith("/")) {
    return null;
  }

  return configured.replace(/\/$/, "");
}

function localFallback(options: {
  q?: string;
  category?: string;
  featured?: boolean;
  limit?: number;
}) {
  let filtered = localProducts;

  if (options.category) {
    filtered = filtered.filter((product) => product.category === options.category);
  }
  if (options.featured) {
    filtered = filtered.filter((product) => product.featured);
  }
  if (options.q) {
    const needle = options.q.toLowerCase();
    filtered = filtered.filter((product) =>
      [product.name.bn, product.name.en, product.shortDescription.bn, product.shortDescription.en]
        .join(" ")
        .toLowerCase()
        .includes(needle),
    );
  }

  return filtered.slice(0, options.limit ?? 100);
}

export async function getStoreProducts(options: {
  q?: string;
  category?: string;
  featured?: boolean;
  limit?: number;
} = {}): Promise<Product[]> {
  "use cache";
  cacheLife("minutes");
  cacheTag("store-products");

  const base = apiBase();

  if (!base) {
    return localFallback(options);
  }

  const params = new URLSearchParams({
    limit: String(options.limit ?? 100),
    page: "1",
  });

  if (options.q) params.set("q", options.q);
  if (options.category) params.set("category", options.category);
  if (options.featured) params.set("featured", "true");

  try {
    const response = await fetch(`${base}/products?${params.toString()}`, {
      next: { revalidate: 60, tags: ["store-products"] },
    });

    if (!response.ok) {
      return localFallback(options);
    }

    const payload = (await response.json()) as { products?: ApiProduct[] };

    if (!Array.isArray(payload.products)) {
      return localFallback(options);
    }

    return payload.products.map(mapProduct);
  } catch {
    return localFallback(options);
  }
}

export async function getStoreProduct(slug: string): Promise<Product | undefined> {
  "use cache";
  cacheLife("minutes");

  const base = apiBase();

  if (!base) {
    return localProducts.find((product) => product.slug === slug);
  }

  try {
    const response = await fetch(`${base}/products/${encodeURIComponent(slug)}`, {
      next: { revalidate: 60, tags: ["store-products"] },
    });

    if (!response.ok) {
      return localProducts.find((product) => product.slug === slug);
    }

    const payload = (await response.json()) as { product?: ApiProduct };

    if (!payload.product) {
      return localProducts.find((product) => product.slug === slug);
    }

    return mapProduct(payload.product);
  } catch {
    return localProducts.find((product) => product.slug === slug);
  }
}

function mapCategory(category: ApiCategory): Category {
  const local = categories.find((item) => item.slug === category.slug);

  return {
    slug: category.slug,
    name: {
      bn: localeValue(category.name, local?.name.bn ?? category.slug),
      en: category.name?.en || category.name?.bn || local?.name.en || category.slug,
    },
    description: {
      bn: localeValue(category.description, local?.description.bn ?? ""),
      en:
        category.description?.en ||
        category.description?.bn ||
        local?.description.en ||
        "",
    },
    icon: local?.icon ?? "wellness",
    gradient: local?.gradient ?? "from-[#f6dbe3] to-[#fdf2f5]",
    productCount: Number(category.product_count) || 0,
  };
}

export async function getStoreCategories(): Promise<Category[]> {
  "use cache";
  cacheLife("minutes");
  cacheTag("store-categories");

  const base = apiBase();

  if (!base) {
    return categories;
  }

  try {
    const response = await fetch(`${base}/categories`, {
      next: { revalidate: 60, tags: ["store-categories"] },
    });

    if (!response.ok) {
      return categories;
    }

    const payload = (await response.json()) as { categories?: ApiCategory[] };

    if (!Array.isArray(payload.categories)) {
      return categories;
    }

    return payload.categories.map(mapCategory);
  } catch {
    return categories;
  }
}

export async function getStoreCategory(
  slug: string,
): Promise<Category | undefined> {
  "use cache";
  cacheLife("minutes");
  cacheTag("store-categories");

  const all = await getStoreCategories();
  return all.find((category) => category.slug === slug);
}
