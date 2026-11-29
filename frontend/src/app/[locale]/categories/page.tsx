import type { Metadata } from "next";
import { ArrowRight, MessageCircle } from "lucide-react";
import { getTranslations } from "next-intl/server";

import { CategoryCards } from "@/components/category-cards";
import { NewsletterSection } from "@/components/home/newsletter-section";
import { PageHero } from "@/components/page-hero";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import { getStoreCategories } from "@/lib/catalog-api";
import { container } from "@/lib/styles";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("CategoriesPage");

  return {
    title: t("eyebrow"),
    description: t("subtitle"),
  };
}

export default async function CategoriesPage() {
  const t = await getTranslations("CategoriesPage");
  const navT = await getTranslations("Nav");
  const categories = await getStoreCategories();

  return (
    <>
      <PageHero
        eyebrow={t("eyebrow")}
        title={t("title")}
        description={t("subtitle")}
        crumbs={[
          { label: navT("home"), href: "/" },
          { label: navT("categories") },
        ]}
      />

      <section className={container}>
        <div className="py-10 sm:py-14">
          <CategoryCards categories={categories} />

          <div className="mt-10 flex flex-col items-start justify-between gap-5 rounded-[1.8rem] bg-forest-deep px-6 py-7 text-cream sm:flex-row sm:items-center sm:px-8">
            <div className="max-w-xl">
              <p className="flex items-center gap-2 font-display text-xl font-semibold">
                <MessageCircle className="size-5 text-gold" strokeWidth={1.7} />
                {t("helpTitle")}
              </p>
              <p className="mt-1.5 text-[12.5px] leading-6 text-cream/60">
                {t("helpDescription")}
              </p>
            </div>
            <Link
              href="/contact"
              className={buttonVariants({
                className:
                  "h-10 shrink-0 rounded-full bg-gold px-5 text-[12px] font-bold text-forest-deep hover:bg-[#a45f6a]",
              })}
            >
              {t("helpCta")}
              <ArrowRight className="size-3.5" />
            </Link>
          </div>
        </div>
      </section>

      <NewsletterSection />
    </>
  );
}
