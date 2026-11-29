import { ArrowRight } from "lucide-react";
import { getLocale, getTranslations } from "next-intl/server";

import { ProductCard } from "@/components/product-card";
import { SectionHeading } from "@/components/section-heading";
import { Link } from "@/i18n/navigation";
import type { StorefrontHomeContent } from "@/lib/api";
import { getFeaturedProducts, type Locale } from "@/lib/catalog";
import { getStoreProducts } from "@/lib/catalog-api";
import { siteCopy } from "@/lib/site-copy";
import { container } from "@/lib/styles";

export async function Bestsellers({
  content,
}: {
  content?: StorefrontHomeContent["bestsellers"];
}) {
  const t = await getTranslations("Products");
  const locale = (await getLocale()) as Locale;
  const featured = await getStoreProducts({ featured: true, limit: 4 });
  const products = featured.length > 0 ? featured : getFeaturedProducts(4);
  const copy = (value: Parameters<typeof siteCopy>[0], fallback: string) =>
    siteCopy(value, locale, fallback);

  return (
    <section
      id="bestsellers"
      className="scroll-mt-24 border-y border-border/60 bg-card/40 py-14 sm:py-18 lg:py-20"
    >
      <div className={container}>
        <SectionHeading
          eyebrow={copy(content?.eyebrow, t("eyebrow"))}
          title={copy(content?.title, t("title"))}
          description={copy(content?.subtitle, t("subtitle"))}
          action={
            <Link
              href="/shop"
              className="group inline-flex items-center gap-1.5 text-[13px] font-semibold text-forest transition-colors hover:text-clay"
            >
              {t("viewAll")}
              <ArrowRight className="size-4 transition-transform group-hover:translate-x-0.5" />
            </Link>
          }
        />

        <div className="mt-8 grid grid-cols-2 gap-x-3 gap-y-6 md:grid-cols-4 md:gap-x-4 md:gap-y-7">
          {products.map((product) => (
            <ProductCard key={product.slug} product={product} />
          ))}
        </div>
      </div>
    </section>
  );
}
