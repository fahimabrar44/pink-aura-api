import type { ReactNode } from "react";

import { cn } from "@/lib/utils";

export function PageTitle({
  eyebrow,
  title,
  description,
  action,
  className,
}: {
  eyebrow?: string;
  title: string;
  description?: string;
  action?: ReactNode;
  className?: string;
}) {
  return (
    <div
      className={cn(
        "flex flex-col gap-4 sm:flex-row sm:items-end sm:justify-between sm:gap-6",
        className,
      )}
    >
      <div className="max-w-2xl">
        {eyebrow ? (
          <p className="flex items-center gap-2 ds-eyebrow">
            <span className="h-px w-5 bg-clay/60" />
            {eyebrow}
          </p>
        ) : null}
        <h1 className="mt-2.5 ds-page-title">{title}</h1>
        {description ? (
          <p className="mt-2.5 ds-page-copy">{description}</p>
        ) : null}
      </div>
      {action ? <div className="shrink-0">{action}</div> : null}
    </div>
  );
}
