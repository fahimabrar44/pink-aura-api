import type { Metadata } from "next";
import { getTranslations } from "next-intl/server";

import { CheckoutView } from "@/components/checkout/checkout-view";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Checkout");

  return {
    title: t("title"),
    description: t("description"),
    robots: { index: false, follow: false },
  };
}

export default function CheckoutPage() {
  return <CheckoutView />;
}
