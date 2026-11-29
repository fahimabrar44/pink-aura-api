import { locale as localeParam } from "next/root-params";
import type { ReactNode } from "react";

import { SiteFooter } from "@/components/site-footer";
import { SiteHeader } from "@/components/site-header";
import { SiteOffers } from "@/components/site-offers";
import { SupportWidget } from "@/components/support-widget";
import { getStoreCategories } from "@/lib/catalog-api";
import type { Locale } from "@/lib/catalog";
import { getSiteContent } from "@/lib/site";
import { siteCopy } from "@/lib/site-copy";

export default async function StorefrontLayout({
  children,
}: {
  children: ReactNode;
}) {
  const locale = (await localeParam()) as Locale;
  const site = await getSiteContent();
  const categories = await getStoreCategories();
  const announcement = siteCopy(
    site.home.announcement?.message,
    locale,
    "",
  );

  return (
    <>
      <SiteHeader announcement={announcement} categories={categories} />
      <SiteOffers banners={site.banners} />
      <main id="main-content" className="flex-1">
        {children}
      </main>
      <SiteFooter categories={categories} />
      <SupportWidget />
    </>
  );
}
