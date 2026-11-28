import { ChevronRight } from "lucide-react";
import type { ReactNode } from "react";

import { Link } from "@/i18n/navigation";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

export type PageCrumb = {
  label: string;
  href?: string;
};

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
        <nav
          aria-label="Breadcrumb"
          className="flex flex-wrap items-center gap-1.5 text-[11px] font-medium text-muted-foreground"
        >
          {crumbs.map((crumb, index) => (
            <span key={`${crumb.label}-${index}`} className="flex items-center gap-1.5">
              {index > 0 ? (
                <ChevronRight className="size-3 text-muted-foreground/50" />
              ) : null}
              {crumb.href ? (
                <Link
                  href={crumb.href}
                  className="transition-colors hover:text-forest"
                >
                  {crumb.label}
                </Link>
              ) : (
                <span className="text-forest">{crumb.label}</span>
              )}
            </span>
          ))}
        </nav>

        <div className="mt-5 flex flex-col gap-4 sm:flex-row sm:items-end sm:justify-between">
          <div className="max-w-2xl">
            <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay sm:text-[10px]">
              <span className="h-px w-5 bg-clay/60" />
              {eyebrow}
            </p>
            <h1 className="mt-2.5 font-display text-[1.9rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.4rem] lg:text-[2.65rem]">
              {title}
            </h1>
            {description ? (
              <p className="mt-2.5 max-w-xl text-[13px] leading-6 text-muted-foreground sm:text-sm">
                {description}
              </p>
            ) : null}
          </div>
          {action ? <div className="shrink-0">{action}</div> : null}
        </div>

        {children}
      </div>
    </section>
  );
}
