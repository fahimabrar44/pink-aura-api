import { ArrowRight } from "lucide-react";
import { useTranslations } from "next-intl";

import { CategoryCards } from "@/components/category-cards";
import { SectionHeading } from "@/components/section-heading";
import { Link } from "@/i18n/navigation";
import { container } from "@/lib/styles";

export function CategoryGrid() {
  const t = useTranslations("Categories");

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

        <CategoryCards className="mt-8" />
      </div>
    </section>
  );
}
