import type { Metadata } from "next";
import { getLocale, getTranslations } from "next-intl/server";

import { Bestsellers } from "@/components/home/bestsellers";
import { CategoryGrid } from "@/components/home/category-grid";
import { Hero } from "@/components/home/hero";
import { NewsletterSection } from "@/components/home/newsletter-section";
import { StorySection } from "@/components/home/story-section";
import { Testimonials } from "@/components/home/testimonials";
import { TrustStrip } from "@/components/home/trust-strip";
import type { Locale } from "@/lib/catalog";
import { getSiteContent } from "@/lib/site";
import { siteCopy } from "@/lib/site-copy";

export async function generateMetadata(): Promise<Metadata> {
  const [site, locale, t] = await Promise.all([
    getSiteContent(),
    getLocale(),
    getTranslations("Metadata"),
  ]);
  const typedLocale = locale as Locale;
  const description = siteCopy(
    site.home.hero?.description,
    typedLocale,
    t("description"),
  );

  return {
    title: siteCopy(site.home.hero?.titleLine1, typedLocale, t("title")),
    description,
    openGraph: {
      title: siteCopy(site.home.hero?.titleLine1, typedLocale, t("title")),
      description,
    },
  };
}

export default async function HomePage() {
  const site = await getSiteContent();

  return (
    <>
      <Hero content={site.home.hero} />
      <TrustStrip />
      <CategoryGrid />
      <Bestsellers content={site.home.bestsellers} />
      <StorySection content={site.home.story} />
      <Testimonials />
      <NewsletterSection content={site.home.newsletter} />
    </>
  );
}
