import { ArrowRight } from "lucide-react";
import { getTranslations } from "next-intl/server";

import { CategoryCards } from "@/components/category-cards";
import { SectionHeading } from "@/components/section-heading";
import { Link } from "@/i18n/navigation";
import { getStoreCategories } from "@/lib/catalog-api";
import { container } from "@/lib/styles";

export async function CategoryGrid() {
  const t = await getTranslations("Categories");
  const categories = await getStoreCategories();

  return (
    <section id="categories" className="scroll-mt-24 py-14 sm:py-18 lg:py-20">
      <div className={container}>
        <SectionHeading
          eyebrow={t("eyebrow")}
          title={t("title")}
          description={t("subtitle")}
          action={
            <Link
              href="/categories"
              className="group inline-flex items-center gap-1.5 text-[13px] font-semibold text-forest transition-colors hover:text-clay"
            >
              {t("viewAll")}
              <ArrowRight className="size-4 transition-transform group-hover:translate-x-0.5" />
            </Link>
          }
        />

        <CategoryCards className="mt-8" categories={categories} />
      </div>
    </section>
  );
}
