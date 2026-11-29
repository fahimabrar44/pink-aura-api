import type { LucideIcon } from "lucide-react";
import type { ReactNode } from "react";

import { cn } from "@/lib/utils";

export function EmptyState({
  icon: Icon,
  title,
  description,
  action,
  headingLevel = "h2",
  className,
}: {
  icon: LucideIcon;
  title: string;
  description: string;
  action?: ReactNode;
  headingLevel?: "h1" | "h2";
  className?: string;
}) {
  const Heading = headingLevel;

  return (
    <div
      className={cn(
        "ds-panel border-dashed border-forest/20 bg-card/60 px-6 py-14 text-center sm:py-16",
        className,
      )}
    >
      <span className="mx-auto flex size-14 items-center justify-center rounded-full bg-forest/8 text-forest">
        <Icon className="size-6" strokeWidth={1.6} />
      </span>
      <Heading className="mt-4 font-display text-2xl font-semibold text-forest-deep">
        {title}
      </Heading>
      <p className="mx-auto mt-2 max-w-md text-sm leading-6 text-muted-foreground">
        {description}
      </p>
      {action ? <div className="mt-5 flex justify-center">{action}</div> : null}
    </div>
  );
}
