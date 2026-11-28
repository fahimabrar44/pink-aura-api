import type { Metadata } from "next";
import { getTranslations } from "next-intl/server";

import { AuthShell } from "@/components/auth/auth-shell";
import { RegisterForm } from "@/components/auth/register-form";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Auth");

  return {
    title: t("registerTitle"),
    description: t("registerSubtitle"),
    robots: { index: false, follow: false },
  };
}

export default async function RegisterPage() {
  const t = await getTranslations("Auth");

  return (
    <AuthShell title={t("registerTitle")} subtitle={t("registerSubtitle")}>
      <RegisterForm />
    </AuthShell>
  );
}
