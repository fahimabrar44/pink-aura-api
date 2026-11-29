import { BadgeCheck, LockKeyhole, Sparkles } from "lucide-react";
import { useTranslations } from "next-intl";
import type { ReactNode } from "react";

import { container } from "@/lib/styles";

export function AuthShell({
  title,
  subtitle,
  children,
}: {
  title: string;
  subtitle: string;
  children: ReactNode;
}) {
  const t = useTranslations("Auth");
  const testimonialT = useTranslations("Testimonials");

  const benefits = [t("benefit1"), t("benefit2"), t("benefit3")];

  return (
    <section className={container}>
      <div className="mx-auto max-w-5xl py-10 sm:py-14">
        <div className="grid overflow-hidden rounded-[2rem] border border-border/60 bg-card shadow-[0_24px_60px_-45px_rgba(85,24,42,0.45)] md:grid-cols-[0.88fr_1.12fr]">
          <div className="relative isolate hidden flex-col overflow-hidden bg-forest-deep p-6 text-cream sm:p-8 md:flex">
            <div className="pointer-events-none absolute -right-20 -top-20 -z-10 size-56 rounded-full bg-forest/80 blur-3xl" />
            <div className="pointer-events-none absolute -bottom-24 -left-16 -z-10 size-56 rounded-full bg-gold/10 blur-3xl" />

            <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-gold">
              <Sparkles className="size-3.5" />
              Pink Aura Wellness
            </p>
            <h2 className="mt-4 max-w-xs font-display text-[1.85rem] font-semibold leading-tight">
              {t("welcomeTitle")}
            </h2>
            <p className="mt-2.5 max-w-xs text-[12.5px] leading-6 text-cream/60">
              {t("welcomeText")}
            </p>

            <ul className="mt-6 space-y-3">
              {benefits.map((benefit) => (
                <li
                  key={benefit}
                  className="flex items-start gap-2.5 text-[12px] leading-5 text-cream/80"
                >
                  <span className="mt-0.5 flex size-5 shrink-0 items-center justify-center rounded-full bg-cream/10 text-gold">
                    <BadgeCheck className="size-3" strokeWidth={2} />
                  </span>
                  {benefit}
                </li>
              ))}
            </ul>

            <div className="mt-auto pt-8">
              <blockquote className="rounded-2xl border border-cream/10 bg-cream/5 p-4">
                <p className="text-[11px] leading-5 text-cream/65">
                  “{testimonialT("items.one.quote")}”
                </p>
                <footer className="mt-2 text-[9px] font-semibold uppercase tracking-[0.12em] text-gold/80">
                  {testimonialT("items.one.name")}
                </footer>
              </blockquote>
              <p className="mt-4 flex items-center gap-2 text-[10px] text-cream/40">
                <LockKeyhole className="size-3.5 text-gold/70" />
                {t("secureNote")}
              </p>
            </div>
          </div>


          <div className="p-5 sm:p-8">
            <p className="text-[9px] font-bold uppercase tracking-[0.2em] text-clay">
              {t("login")} / {t("register")}
            </p>
            <h1 className="mt-2 font-display text-[1.9rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep">
              {title}
            </h1>
            <p className="mt-1.5 text-[12.5px] leading-5 text-muted-foreground">
              {subtitle}
            </p>
            <div className="mt-6">{children}</div>
          </div>
        </div>
      </div>
    </section>
  );
}
