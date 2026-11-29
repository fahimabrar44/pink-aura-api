import type { Metadata } from "next";
import {
  Manrope,
  Noto_Sans_Bengali,
  Noto_Serif_Bengali,
  Playfair_Display,
} from "next/font/google";
import { notFound } from "next/navigation";
import { locale as localeParam } from "next/root-params";
import { hasLocale, NextIntlClientProvider } from "next-intl";
import { getTranslations } from "next-intl/server";

import { AuthBootstrap } from "@/components/auth/auth-bootstrap";
import { SiteFooter } from "@/components/site-footer";
import { SiteHeader } from "@/components/site-header";
import { SiteOffers } from "@/components/site-offers";
import { routing } from "@/i18n/routing";
import { getStoreCategories } from "@/lib/catalog-api";
import type { Locale } from "@/lib/catalog";
import { getSiteContent } from "@/lib/site";
import { siteCopy } from "@/lib/site-copy";

import "../globals.css";

const manrope = Manrope({
  subsets: ["latin"],
  variable: "--font-manrope",
  display: "swap",
});

const playfair = Playfair_Display({
  subsets: ["latin"],
  variable: "--font-playfair",
  display: "swap",
});

const bengaliSans = Noto_Sans_Bengali({
  subsets: ["bengali", "latin"],
  variable: "--font-bengali-sans",
  display: "swap",
});

const bengaliSerif = Noto_Serif_Bengali({
  subsets: ["bengali", "latin"],
  variable: "--font-bengali-serif",
  display: "swap",
  weight: ["400", "500", "600", "700"],
});

export function generateStaticParams() {
  return routing.locales.map((locale) => ({ locale }));
}

export async function generateMetadata(): Promise<Metadata> {
  const locale = await localeParam();
  const t = await getTranslations("Metadata");
  const siteUrl = process.env.NEXT_PUBLIC_SITE_URL ?? "http://localhost:3000";
  const description = t("description");

  return {
    metadataBase: new URL(siteUrl),
    title: {
      default: t("title"),
      template: `%s · Pink Aura Wellness`,
    },
    description,
    applicationName: "Pink Aura Wellness",
    openGraph: {
      type: "website",
      siteName: "Pink Aura Wellness",
      title: t("title"),
      description,
      locale: locale === "bn" ? "bn_BD" : "en_US",
      url: "/",
    },
    twitter: {
      card: "summary_large_image",
      title: t("title"),
      description,
    },
    robots: {
      index: true,
      follow: true,
    },
  };
}

export default async function LocaleLayout({ children }: LayoutProps<"/[locale]">) {
  const locale = await localeParam();

  if (!hasLocale(routing.locales, locale)) {
    notFound();
  }

  const site = await getSiteContent();
  const categories = await getStoreCategories();
  const announcement = siteCopy(
    site.home.announcement?.message,
    locale as Locale,
    "",
  );

  return (
    <html
      lang={locale}
      className={`${manrope.variable} ${playfair.variable} ${bengaliSans.variable} ${bengaliSerif.variable} h-full antialiased`}
    >
      <body className="flex min-h-dvh flex-col bg-background text-foreground">
        <NextIntlClientProvider>
          <AuthBootstrap />
          <a
            href="#main-content"
            className="sr-only focus:not-sr-only focus:fixed focus:left-4 focus:top-4 focus:z-100 focus:rounded-full focus:bg-forest focus:px-5 focus:py-2.5 focus:text-sm focus:font-medium focus:text-cream"
          >
            Skip to content
          </a>
          <SiteHeader announcement={announcement} categories={categories} />
          <SiteOffers banners={site.banners} />
          <main id="main-content" className="flex-1">
            {children}
          </main>
          <SiteFooter categories={categories} />
        </NextIntlClientProvider>
      </body>
    </html>
  );
}
