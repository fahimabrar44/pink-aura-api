import type { ReactNode } from "react";

import { cn } from "@/lib/utils";

export function SectionHeading({
  eyebrow,
  title,
  description,
  action,
  className,
}: {
  eyebrow: string;
  title: string;
  description?: string;
  action?: ReactNode;
  className?: string;
}) {
  return (
    <div
      className={cn(
        "flex flex-col gap-4 sm:flex-row sm:items-end sm:justify-between sm:gap-8",
        className,
      )}
    >
      <div className="max-w-2xl">
        <p className="flex items-center gap-2 ds-eyebrow">
          <span className="h-px w-5 bg-clay/60" />
          {eyebrow}
        </p>
        <h2 className="mt-2.5 ds-section-title">{title}</h2>
        {description ? (
          <p className="mt-2.5 ds-page-copy">{description}</p>
        ) : null}
      </div>
      {action ? <div className="shrink-0">{action}</div> : null}
    </div>
  );
}
