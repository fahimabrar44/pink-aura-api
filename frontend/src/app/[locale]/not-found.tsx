import { ArrowRight, Home } from "lucide-react";
import { useTranslations } from "next-intl";

import { Link } from "@/i18n/navigation";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export default function NotFound() {
  const t = useTranslations("NotFound");

  return (
    <div
      className={cn(
        container,
        "flex min-h-[60vh] flex-col items-center justify-center py-20 text-center",
      )}
    >
      <p className="font-display text-[6rem] font-semibold leading-none text-forest/10 sm:text-[9rem]">
        404
      </p>
      <h1 className="-mt-4 font-display text-3xl font-semibold text-forest-deep sm:text-4xl">
        {t("title")}
      </h1>
      <p className="mt-3 max-w-md text-sm leading-6 text-muted-foreground">
        {t("description")}
      </p>
      <div className="mt-6 flex flex-col gap-2 sm:flex-row">
        <Link
          href="/shop"
          className="inline-flex h-11 items-center justify-center gap-1.5 rounded-full bg-forest px-6 text-xs font-semibold text-cream transition-colors hover:bg-forest-deep"
        >
          {t("cta")}
          <ArrowRight className="size-3.5" />
        </Link>
        <Link
          href="/"
          className="inline-flex h-11 items-center justify-center gap-1.5 rounded-full border border-forest/20 px-6 text-xs font-semibold text-forest transition-colors hover:bg-forest/5"
        >
          <Home className="size-3.5" />
          Pink Aura Wellness
        </Link>
      </div>
    </div>
  );
}
