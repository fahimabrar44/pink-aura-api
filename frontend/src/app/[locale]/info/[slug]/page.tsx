import {
  ArrowRight,
  ChevronRight,
  Clock3,
  FileText,
  LifeBuoy,
  Mail,
  MessageCircleQuestion,
} from "lucide-react";
import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { getLocale, getTranslations } from "next-intl/server";
import { Suspense } from "react";

import { PageHero } from "@/components/page-hero";
import { Link } from "@/i18n/navigation";
import type { Locale } from "@/lib/catalog";
import { getContentPage } from "@/lib/site";
import { infoContent, type InfoPageContent, type InfoSection } from "@/lib/site-content";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const infoSlugs = {
  faq: "links.faq",
  shipping: "links.shipping",
  returns: "links.returns",
  privacy: "links.privacy",
  terms: "links.terms",
} as const;

type InfoSlug = keyof typeof infoSlugs;

const infoOrder: InfoSlug[] = [
  "faq",
  "shipping",
  "returns",
  "privacy",
  "terms",
];

function isInfoSlug(value: string): value is InfoSlug {
  return value in infoSlugs;
}

function markdownToSections(markdown: string, pageTitle: string): InfoSection[] {
  const sections: InfoSection[] = [];
  let heading = "Details";
  let paragraphs: string[] = [];
  let bullets: string[] = [];

  function flush() {
    if (paragraphs.length === 0 && bullets.length === 0) {
      return;
    }

    sections.push({
      heading: { bn: heading, en: heading },
      ...(paragraphs.length > 0
        ? { paragraphs: paragraphs.map((text) => ({ bn: text, en: text })) }
        : {}),
      ...(bullets.length > 0
        ? { bullets: bullets.map((text) => ({ bn: text, en: text })) }
        : {}),
    });
    paragraphs = [];
    bullets = [];
  }

  for (const rawLine of markdown.split(/\r?\n/)) {
    const line = rawLine.trim();

    if (!line) {
      flush();
      continue;
    }

    if (line.startsWith("# ")) {
      const title = line.slice(2).trim();
      if (title && title.toLowerCase() !== pageTitle.toLowerCase()) {
        flush();
        heading = title;
      }
      continue;
    }

    if (line.startsWith("## ") || line.startsWith("### ")) {
      flush();
      heading = line.replace(/^#{2,3}\s+/, "").trim() || "Details";
      continue;
    }

    if (line.startsWith("- ") || line.startsWith("* ")) {
      bullets.push(line.slice(2).trim());
      continue;
    }

    paragraphs.push(line);
  }

  flush();
  return sections;
}

function pageToInfoContent(page: {
  title: string;
  body_md: string;
  seo_description: string | null;
  published_at: string | null;
}): InfoPageContent {
  const sections = markdownToSections(page.body_md, page.title);
  const intro =
    page.seo_description ||
    sections.flatMap((section) => section.paragraphs ?? [])[0]?.en ||
    page.title;
  const updated = page.published_at
    ? new Date(page.published_at).toLocaleDateString("en-GB", {
        day: "numeric",
        month: "short",
        year: "numeric",
      })
    : new Date().toLocaleDateString("en-GB", {
        day: "numeric",
        month: "short",
        year: "numeric",
      });

  return {
    title: { bn: page.title, en: page.title },
    intro: { bn: intro, en: intro },
    updated: { bn: `আপডেট ${updated}`, en: `Updated ${updated}` },
    sections,
  };
}

type InfoPageProps = {
  params: Promise<{ locale: string; slug: string }>;
};

export function generateStaticParams() {
  return infoOrder.map((slug) => ({ slug }));
}

export async function generateMetadata({
  params,
}: InfoPageProps): Promise<Metadata> {
  const { slug } = await params;

  if (!isInfoSlug(slug)) {
    const page = await getContentPage(slug);

    if (!page) {
      return { title: "Information" };
    }

    return {
      title: page.seo_title ?? page.title,
      description: page.seo_description ?? undefined,
    };
  }

  const locale = (await getLocale()) as Locale;
  const content = infoContent[slug];

  return {
    title: content.title[locale],
    description: content.intro[locale],
  };
}

function InfoSkeleton() {
  return (
    <div className={cn(container, "animate-pulse py-10 sm:py-16")} aria-busy="true">
      <div className="mx-auto max-w-3xl">
        <div className="h-3 w-32 rounded bg-muted" />
        <div className="mt-8 h-4 w-20 rounded bg-muted" />
        <div className="mt-3 h-9 w-2/3 rounded bg-muted" />
        <div className="mt-6 h-64 rounded-[2rem] bg-muted" />
      </div>
    </div>
  );
}

async function InfoContent({ params }: InfoPageProps) {
  const { slug } = await params;
  const localContent = isInfoSlug(slug) ? infoContent[slug] : null;
  const apiPage = localContent ? null : await getContentPage(slug);

  if (!localContent && !apiPage) {
    notFound();
  }

  const content = localContent ?? pageToInfoContent(apiPage!);
  const locale = (await getLocale()) as Locale;
  const t = await getTranslations("Info");
  const navT = await getTranslations("Nav");
  const footerT = await getTranslations("Footer");
  const otherPages = infoOrder.filter((item) => item !== slug);

  return (
    <>
      <PageHero
        eyebrow={t("eyebrow")}
        title={content.title[locale]}
        description={content.intro[locale]}
        crumbs={[
          { label: navT("home"), href: "/" },
          { label: content.title[locale] },
        ]}
      />

      <section className={container}>
        <div className="grid gap-8 py-10 sm:py-14 md:grid-cols-[minmax(0,1fr)_260px] md:items-start md:gap-10">
          <article className="min-w-0">
            <p className="flex items-center gap-1.5 text-[10px] font-medium text-muted-foreground">
              <Clock3 className="size-3" />
              {content.updated[locale]}
            </p>

            {content.faqs && content.faqs.length > 0 ? (
              <div className="mt-6 space-y-2.5">
                {content.faqs.map((faq, index) => (
                  <details
                    key={faq.question.bn}
                    className="group rounded-[1.2rem] border border-border/70 bg-card px-4 py-1 shadow-xs open:bg-card sm:px-5"
                    open={index === 0}
                  >
                    <summary className="flex cursor-pointer list-none items-center justify-between gap-4 py-3.5 text-[13px] font-semibold text-forest-deep [&::-webkit-details-marker]:hidden">
                      {faq.question[locale]}
                      <ChevronRight className="size-4 shrink-0 text-forest/40 transition-transform duration-200 group-open:rotate-90" />
                    </summary>
                    <p className="border-t border-border/60 pb-4 pt-3 text-[12.5px] leading-6 text-muted-foreground">
                      {faq.answer[locale]}
                    </p>
                  </details>
                ))}
              </div>
            ) : null}

            {content.sections.length > 0 ? (
              <div className="mt-6 space-y-6">
                {content.sections.map((section, sectionIndex) => (
                  <section
                    key={`${section.heading.bn}-${sectionIndex}`}
                    className="rounded-[1.4rem] border border-border/70 bg-card p-5 shadow-xs sm:p-6"
                  >
                    <h2 className="font-display text-xl font-semibold text-forest-deep">
                      {section.heading[locale]}
                    </h2>

                    {section.paragraphs?.map((paragraph, paragraphIndex) => (
                      <p
                        key={`${paragraph.bn}-${paragraphIndex}`}
                        className="mt-2.5 text-[12.5px] leading-6 text-muted-foreground"
                      >
                        {paragraph[locale]}
                      </p>
                    ))}

                    {section.bullets && section.bullets.length > 0 ? (
                      <ul className="mt-3 space-y-2">
                        {section.bullets.map((bullet, bulletIndex) => (
                          <li
                            key={`${bullet.bn}-${bulletIndex}`}
                            className="flex items-start gap-2.5 text-[12.5px] leading-5 text-muted-foreground"
                          >
                            <span className="mt-1.5 size-1.5 shrink-0 rounded-full bg-clay" />
                            {bullet[locale]}
                          </li>
                        ))}
                      </ul>
                    ) : null}
                  </section>
                ))}
              </div>
            ) : null}

            {slug === "faq" ? (
              <div className="mt-6 flex items-start gap-3 rounded-[1.4rem] bg-[#fbe7ed] p-5">
                <span className="flex size-9 shrink-0 items-center justify-center rounded-full bg-forest text-cream">
                  <MessageCircleQuestion className="size-4" strokeWidth={1.8} />
                </span>
                <div>
                  <p className="text-[12.5px] font-semibold text-forest-deep">
                    {t("stillHaveQuestions")}
                  </p>
                  <p className="mt-1 text-[11.5px] leading-5 text-forest/60">
                    {t("stillHaveQuestionsDescription")}
                  </p>
                  <Link
                    href="/contact"
                    className="mt-2 inline-flex items-center gap-1 text-[11px] font-semibold text-forest underline underline-offset-4"
                  >
                    {t("contactCta")}
                    <ArrowRight className="size-3" />
                  </Link>
                </div>
              </div>
            ) : null}
          </article>

          <aside className="space-y-4 md:sticky md:top-28">
            <div className="rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs">
              <p className="flex items-center gap-1.5 text-[9px] font-bold uppercase tracking-[0.16em] text-muted-foreground">
                <FileText className="size-3.5 text-forest" />
                {t("otherPages")}
              </p>
              <ul className="mt-3 space-y-0.5">
                {otherPages.map((item) => (
                  <li key={item}>
                    <Link
                      href={`/info/${item}`}
                      className="flex items-center justify-between gap-2 rounded-lg px-2 py-2 text-[12px] font-medium text-forest/70 transition-colors hover:bg-forest/5 hover:text-forest"
                    >
                      {footerT(infoSlugs[item])}
                      <ChevronRight className="size-3.5 text-forest/30" />
                    </Link>
                  </li>
                ))}
              </ul>
            </div>

            <div className="rounded-[1.4rem] bg-forest-deep p-5 text-cream">
              <span className="flex size-9 items-center justify-center rounded-full bg-cream/10 text-gold">
                <LifeBuoy className="size-4" strokeWidth={1.8} />
              </span>
              <p className="mt-3 font-display text-lg font-semibold leading-snug">
                {t("helpTitle")}
              </p>
              <p className="mt-1 text-[11px] leading-5 text-cream/55">
                {t("helpDescription")}
              </p>
              <Link
                href="/contact"
                className="mt-3 flex h-9 items-center justify-center gap-1.5 rounded-full bg-gold text-[10px] font-bold uppercase tracking-[0.1em] text-forest-deep transition-colors hover:bg-[#a45f6a]"
              >
                <Mail className="size-3.5" />
                {t("contactCta")}
              </Link>
            </div>
          </aside>
        </div>
      </section>
    </>
  );
}

export default function InfoPage({ params }: InfoPageProps) {
  return (
    <Suspense fallback={<InfoSkeleton />}>
      <InfoContent params={params} />
    </Suspense>
  );
}
