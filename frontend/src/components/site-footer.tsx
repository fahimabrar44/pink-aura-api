import { Mail, MapPin, Phone } from "lucide-react";
import { useLocale, useTranslations } from "next-intl";

import { BrandLogo } from "@/components/brand-logo";
import { Link } from "@/i18n/navigation";
import type { Category, Locale } from "@/lib/catalog";
import { getCopyrightYear } from "@/lib/copyright";
import { container } from "@/lib/styles";
import { SUPPORT_PHONE } from "@/lib/support";
import { cn } from "@/lib/utils";

async function CopyrightLine({ rights }: { rights: string }) {
  const year = await getCopyrightYear();

  return (
    <p>
      © {year} Pink Aura Wellness. {rights}
    </p>
  );
}

export function SiteFooter({ categories }: { categories: Category[] }) {
  const t = useTranslations("Footer");
  const locale = useLocale() as Locale;

  const columns = [
    {
      title: t("shopTitle"),
      links: [
        { label: t("links.shopAll"), href: "/shop" },
        ...categories.map((category) => ({
          label: category.name[locale],
          href: `/categories/${category.slug}`,
        })),
      ],
    },
    {
      title: t("helpTitle"),
      links: [
        { label: t("links.faq"), href: "/info/faq" },
        { label: t("links.shipping"), href: "/info/shipping" },
        { label: t("links.returns"), href: "/info/returns" },
        { label: t("links.trackOrder"), href: "/track-order" },
        { label: t("links.privacy"), href: "/info/privacy" },
      ],
    },
    {
      title: t("companyTitle"),
      links: [
        { label: t("links.story"), href: "/about" },
        { label: t("links.contact"), href: "/contact" },
        { label: t("links.account"), href: "/account" },
        { label: t("links.terms"), href: "/info/terms" },
      ],
    },
  ];

  return (
    <footer
      id="contact"
      className="relative isolate scroll-mt-24 overflow-hidden bg-forest-deep text-cream"
    >
      <div className="pointer-events-none absolute -right-32 -top-32 -z-10 size-96 rounded-full bg-forest/60 blur-3xl" />
      <div className="pointer-events-none absolute -bottom-40 -left-24 -z-10 size-80 rounded-full bg-gold/10 blur-3xl" />

      <div className={container}>
        <div className="grid grid-cols-2 gap-x-6 gap-y-9 py-12 sm:grid-cols-3 lg:grid-cols-[1.55fr_1fr_1fr_0.9fr] lg:gap-10 lg:py-16">
          <div className="col-span-2 sm:col-span-3 lg:col-span-1">
            <BrandLogo inverted />
            <p className="mt-4 max-w-sm text-[12.5px] leading-6 text-cream/60">
              {t("description")}
            </p>

            <address className="mt-5 space-y-2.5 text-[12px] not-italic text-cream/70">
              <a
                href={`tel:${SUPPORT_PHONE}`}
                className="flex items-center gap-2.5 transition-colors hover:text-gold"
              >
                <Phone className="size-3.5 shrink-0 text-gold" strokeWidth={1.7} />
                {t("phone")}
              </a>
              <a
                href={`mailto:${t("email")}`}
                className="flex items-center gap-2.5 transition-colors hover:text-gold"
              >
                <Mail className="size-3.5 shrink-0 text-gold" strokeWidth={1.7} />
                {t("email")}
              </a>
              <p className="flex items-start gap-2.5">
                <MapPin
                  className="mt-0.5 size-3.5 shrink-0 text-gold"
                  strokeWidth={1.7}
                />
                {t("address")}
              </p>
            </address>
          </div>

          {columns.map((column) => (
            <div key={column.title}>
              <h2 className="text-[9.5px] font-bold uppercase tracking-[0.18em] text-cream/50">
                {column.title}
              </h2>
              <ul className="mt-3.5 space-y-2.5">
                {column.links.map((link) => (
                  <li key={link.href}>
                    <Link
                      href={link.href}
                      className="text-[12.5px] leading-5 text-cream/75 transition-colors hover:text-gold"
                    >
                      {link.label}
                    </Link>
                  </li>
                ))}
              </ul>
            </div>
          ))}
        </div>

        <div className="flex flex-col gap-4 border-t border-cream/10 py-5 text-[10.5px] text-cream/45 lg:flex-row lg:items-center lg:justify-between">
          <CopyrightLine rights={t("rights")} />

          <div className="flex flex-wrap items-center gap-1.5">
            <span className="mr-1 text-[9px] uppercase tracking-[0.14em] text-cream/30">
              {t("paymentsTitle")}
            </span>
            {(["cod", "upi", "card"] as const).map((provider) => (
              <span
                key={provider}
                title={
                  provider === "cod" ? undefined : t("comingSoon")
                }
                className={cn(
                  "rounded-full border px-2.5 py-1 text-[9.5px] font-medium",
                  provider === "cod"
                    ? "border-gold/25 bg-gold/10 text-cream/85"
                    : "border-cream/10 bg-cream/5 text-cream/35",
                )}
              >
                {t(`payments.${provider}`)}
              </span>
            ))}
          </div>

          <p className="text-cream/35">{t("madeIn")}</p>
        </div>
      </div>
    </footer>
  );
}
