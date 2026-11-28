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
        <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay sm:text-[10px]">
          <span className="h-px w-5 bg-clay/60" />
          {eyebrow}
        </p>
        <h2 className="mt-2.5 font-display text-[1.75rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.15rem] lg:text-[2.4rem]">
          {title}
        </h2>
        {description ? (
          <p className="mt-2.5 max-w-xl text-[13px] leading-6 text-muted-foreground sm:text-sm">
            {description}
          </p>
        ) : null}
      </div>
      {action ? <div className="shrink-0">{action}</div> : null}
    </div>
  );
}
