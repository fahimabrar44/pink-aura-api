import {
  ArrowLeft,
  ArrowRight,
  ClipboardCheck,
  MapPin,
  Wallet,
} from "lucide-react";
import type { Metadata } from "next";
import { getTranslations } from "next-intl/server";

import { Link } from "@/i18n/navigation";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Checkout");

  return {
    title: t("title"),
    description: t("description"),
    robots: { index: false, follow: false },
  };
}

export default async function CheckoutPage() {
  const t = await getTranslations("Checkout");
  const cartT = await getTranslations("Cart");

  const steps = [
    {
      icon: MapPin,
      title: t("steps.address.title"),
      description: t("steps.address.description"),
    },
    {
      icon: Wallet,
      title: t("steps.payment.title"),
      description: t("steps.payment.description"),
    },
    {
      icon: ClipboardCheck,
      title: t("steps.confirm.title"),
      description: t("steps.confirm.description"),
    },
  ];

  return (
    <div className={cn(container, "py-12 sm:py-20")}>
      <div className="mx-auto max-w-3xl">
        <p className="text-[10px] font-bold uppercase tracking-[0.22em] text-clay">
          {t("eyebrow")}
        </p>
        <h1 className="mt-2 font-display text-3xl font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-4xl">
          {t("title")}
        </h1>
        <p className="mt-3 max-w-xl text-sm leading-7 text-muted-foreground">
          {t("description")}
        </p>

        <div className="mt-8 rounded-[2rem] border border-border/70 bg-card p-5 shadow-sm sm:p-8">
          <ol className="space-y-5">
            {steps.map((step, index) => (
              <li key={step.title} className="flex gap-4">
                <div className="flex flex-col items-center">
                  <span className="flex size-10 shrink-0 items-center justify-center rounded-full bg-forest/8 text-forest ring-1 ring-forest/10">
                    <step.icon className="size-4.5" strokeWidth={1.7} />
                  </span>
                  {index < steps.length - 1 ? (
                    <span className="mt-2 h-full w-px flex-1 bg-border" />
                  ) : null}
                </div>
                <div className="pb-1">
                  <p className="flex items-center gap-2 text-sm font-semibold text-forest-deep">
                    <span className="flex size-5 items-center justify-center rounded-full bg-forest text-[10px] font-bold text-cream">
                      {index + 1}
                    </span>
                    {step.title}
                  </p>
                  <p className="mt-1 text-xs leading-5 text-muted-foreground">
                    {step.description}
                  </p>
                </div>
              </li>
            ))}
          </ol>

          <div className="mt-7 flex flex-col gap-2 border-t border-border/70 pt-6 sm:flex-row">
            <Link
              href="/cart"
              className="inline-flex h-11 flex-1 items-center justify-center gap-1.5 rounded-full border border-forest/20 px-5 text-xs font-semibold text-forest transition-colors hover:bg-forest/5"
            >
              <ArrowLeft className="size-3.5" />
              {t("backToCart")}
            </Link>
            <Link
              href="/shop"
              className="inline-flex h-11 flex-1 items-center justify-center gap-1.5 rounded-full bg-forest px-5 text-xs font-semibold text-cream transition-colors hover:bg-forest-deep"
            >
              {cartT("continueShopping")}
              <ArrowRight className="size-3.5" />
            </Link>
          </div>
        </div>
      </div>
    </div>
  );
}
