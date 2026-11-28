import { ArrowRight } from "lucide-react";
import { useTranslations } from "next-intl";

import { ProductCard } from "@/components/product-card";
import { SectionHeading } from "@/components/section-heading";
import { Link } from "@/i18n/navigation";
import { getFeaturedProducts } from "@/lib/catalog";
import { container } from "@/lib/styles";

export function Bestsellers() {
  const t = useTranslations("Products");
  const featured = getFeaturedProducts(4);

  return (
    <section
      id="bestsellers"
      className="scroll-mt-24 border-y border-border/60 bg-card/40 py-14 sm:py-18 lg:py-20"
    >
      <div className={container}>
        <SectionHeading
          eyebrow={t("eyebrow")}
          title={t("title")}
          description={t("subtitle")}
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
          {featured.map((product) => (
            <ProductCard key={product.slug} product={product} />
          ))}
        </div>
      </div>
    </section>
  );
}
