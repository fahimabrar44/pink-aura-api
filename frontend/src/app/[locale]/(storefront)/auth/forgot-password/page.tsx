import { ArrowLeft, Mail, ShieldCheck } from "lucide-react";
import type { Metadata } from "next";
import { getTranslations } from "next-intl/server";

import { AuthShell } from "@/components/auth/auth-shell";
import { buttonVariants } from "@/components/ui/button";
import { Link } from "@/i18n/navigation";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Auth");

  return {
    title: t("forgotTitle"),
    description: t("forgotSubtitle"),
    robots: { index: false, follow: false },
  };
}

export default async function ForgotPasswordPage() {
  const t = await getTranslations("Auth");

  return (
    <AuthShell title={t("forgotTitle")} subtitle={t("forgotSubtitle")}>
      <div className="rounded-[1.2rem] bg-forest/5 p-5">
        <span className="flex size-10 items-center justify-center rounded-full bg-forest text-cream">
          <ShieldCheck className="size-4" strokeWidth={1.8} />
        </span>
        <p className="mt-4 text-[12.5px] leading-6 text-forest/75">
          {t("forgotBody")}
        </p>
        <p className="mt-2 text-[10.5px] leading-5 text-muted-foreground">
          {t("forgotNote")}
        </p>
      </div>

      <div className="mt-5 flex flex-col gap-2 sm:flex-row">
        <Link
          href="/contact"
          className={buttonVariants({
            className:
              "h-11 flex-1 rounded-full bg-forest text-[12px] font-semibold text-cream hover:bg-forest-deep",
          })}
        >
          <Mail className="size-4" />
          {t("contactSupport")}
        </Link>
        <Link
          href="/auth/login"
          className={buttonVariants({
            variant: "outline",
            className:
              "h-11 flex-1 rounded-full border-forest/20 bg-card text-[12px] font-semibold text-forest-deep hover:bg-forest/5",
          })}
        >
          <ArrowLeft className="size-4" />
          {t("backToLogin")}
        </Link>
      </div>
    </AuthShell>
  );
}
