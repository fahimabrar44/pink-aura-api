import {
  ArrowRight,
  Clock,
  HelpCircle,
  Mail,
  MapPin,
  Phone,
} from "lucide-react";
import type { Metadata } from "next";
import { getTranslations } from "next-intl/server";

import { ContactForm } from "@/components/contact-form";
import { PageHero } from "@/components/page-hero";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";
import { container } from "@/lib/styles";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("ContactPage");

  return {
    title: t("eyebrow"),
    description: t("subtitle"),
  };
}

export default async function ContactPage() {
  const t = await getTranslations("ContactPage");
  const footerT = await getTranslations("Footer");
  const navT = await getTranslations("Nav");

  return (
    <>
      <PageHero
        eyebrow={t("eyebrow")}
        title={t("title")}
        description={t("subtitle")}
        crumbs={[
          { label: navT("home"), href: "/" },
          { label: navT("contact") },
        ]}
      />

      <section className={container}>
        <div className="grid gap-6 py-10 sm:py-14 md:grid-cols-[0.82fr_1.18fr] md:items-start lg:gap-8">
          <div className="overflow-hidden rounded-[1.8rem] bg-forest-deep p-6 text-cream sm:p-7">
            <p className="text-[9px] font-bold uppercase tracking-[0.18em] text-gold">
              {t("channelsTitle")}
            </p>

            <div className="mt-5 space-y-4">
              <a
                href="tel:+8801700000000"
                className="flex items-start gap-3 rounded-2xl border border-cream/10 bg-cream/5 p-3.5 transition-colors hover:border-cream/20"
              >
                <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-cream/10 text-gold">
                  <Phone className="size-4" strokeWidth={1.8} />
                </span>
                <span>
                  <span className="block text-[10px] font-semibold uppercase tracking-[0.12em] text-cream/40">
                    {t("phoneLabel")}
                  </span>
                  <span className="mt-0.5 block text-[13px] font-medium text-cream">
                    {footerT("phone")}
                  </span>
                </span>
              </a>

              <a
                href={`mailto:${footerT("email")}`}
                className="flex items-start gap-3 rounded-2xl border border-cream/10 bg-cream/5 p-3.5 transition-colors hover:border-cream/20"
              >
                <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-cream/10 text-gold">
                  <Mail className="size-4" strokeWidth={1.8} />
                </span>
                <span className="min-w-0">
                  <span className="block text-[10px] font-semibold uppercase tracking-[0.12em] text-cream/40">
                    {t("emailLabel")}
                  </span>
                  <span className="mt-0.5 block break-all text-[13px] font-medium text-cream">
                    {footerT("email")}
                  </span>
                </span>
              </a>

              <div className="flex items-start gap-3 rounded-2xl border border-cream/10 bg-cream/5 p-3.5">
                <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-cream/10 text-gold">
                  <MapPin className="size-4" strokeWidth={1.8} />
                </span>
                <span>
                  <span className="block text-[10px] font-semibold uppercase tracking-[0.12em] text-cream/40">
                    {t("addressLabel")}
                  </span>
                  <span className="mt-0.5 block text-[12px] leading-5 text-cream/85">
                    {footerT("address")}
                  </span>
                </span>
              </div>
            </div>

            <div className="mt-6 border-t border-cream/10 pt-5">
              <p className="flex items-center gap-2 text-[10px] font-bold uppercase tracking-[0.14em] text-cream/45">
                <Clock className="size-3.5 text-gold" />
                {t("hoursTitle")}
              </p>
              <p className="mt-2 text-[12px] text-cream/75">{t("hours")}</p>
              <p className="mt-2 text-[10.5px] leading-5 text-cream/45">
                {t("responseNote")}
              </p>
            </div>
          </div>

          <div className="rounded-[1.8rem] border border-border/70 bg-card p-5 shadow-xs sm:p-7">
            <h2 className="font-display text-[1.5rem] font-semibold text-forest-deep">
              {t("formTitle")}
            </h2>
            <p className="mt-1 text-[12px] leading-5 text-muted-foreground">
              {t("formDescription")}
            </p>
            <div className="mt-5">
              <ContactForm />
            </div>
          </div>
        </div>
      </section>

      <section className={container}>
        <div className="mb-12 flex flex-col items-start justify-between gap-4 rounded-[1.6rem] border border-border/70 bg-cream/50 px-5 py-5 sm:flex-row sm:items-center sm:px-7 sm:py-6">
          <div className="flex items-start gap-3">
            <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest">
              <HelpCircle className="size-4" strokeWidth={1.8} />
            </span>
            <div>
              <p className="text-[13px] font-semibold text-forest-deep">
                {t("faqTitle")}
              </p>
              <p className="mt-0.5 text-[11.5px] leading-5 text-muted-foreground">
                {t("faqDescription")}
              </p>
            </div>
          </div>
          <Link
            href="/info/faq"
            className={buttonVariants({
              variant: "outline",
              className:
                "h-10 shrink-0 rounded-full border-forest/20 bg-card px-5 text-[12px] font-semibold text-forest-deep hover:bg-forest/5",
            })}
          >
            {t("faqCta")}
            <ArrowRight className="size-3.5" />
          </Link>
        </div>
      </section>
    </>
  );
}
