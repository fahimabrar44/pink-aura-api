import type { Metadata } from "next";
import { getTranslations } from "next-intl/server";

import { CartView } from "@/components/cart/cart-view";

export async function generateMetadata(): Promise<Metadata> {
  const t = await getTranslations("Cart");

  return {
    title: t("title"),
    description: t("subtitle"),
    robots: { index: false, follow: false },
  };
}

export default function CartPage() {
  return <CartView />;
}
