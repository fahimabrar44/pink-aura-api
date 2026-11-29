import type { ReactNode } from "react";

import { Breadcrumbs, type BreadcrumbItem } from "@/components/breadcrumbs";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export type PageCrumb = BreadcrumbItem;

export function PageHero({
  eyebrow,
  title,
  description,
  crumbs,
  action,
  className,
  children,
}: {
  eyebrow: string;
  title: string;
  description?: string;
  crumbs: PageCrumb[];
  action?: ReactNode;
  className?: string;
  children?: ReactNode;
}) {
  return (
    <section className={cn("border-b border-border/60 bg-cream/40", className)}>
      <div className={cn(container, "py-8 sm:py-11")}>
        <Breadcrumbs items={crumbs} />

        <div className="mt-5 flex flex-col gap-4 sm:flex-row sm:items-end sm:justify-between">
          <div className="max-w-2xl">
            <p className="flex items-center gap-2 ds-eyebrow">
              <span className="h-px w-5 bg-clay/60" />
              {eyebrow}
            </p>
            <h1 className="mt-2.5 ds-page-title">{title}</h1>
            {description ? (
              <p className="mt-2.5 ds-page-copy">{description}</p>
            ) : null}
          </div>
          {action ? <div className="shrink-0">{action}</div> : null}
        </div>

        {children}
      </div>
    </section>
  );
}
