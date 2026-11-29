import type { Metadata } from "next";
import type { ReactNode } from "react";
import { getTranslations } from "next-intl/server";

import { AccountShell } from "@/components/account/account-shell";

export const instant = false;

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Account");

  return {
    title: t("title"),
    robots: { index: false, follow: false },
  };
}

export default function AccountLayout({ children }: { children: ReactNode }) {
  return <AccountShell>{children}</AccountShell>;
}
