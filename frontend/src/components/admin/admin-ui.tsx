"use client";

import { AlertCircle, Loader2 } from "lucide-react";
import { useLocale } from "next-intl";
import {
  useCallback,
  useEffect,
  useState,
  type ReactNode,
} from "react";

import { ApiError } from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import type { Locale } from "@/lib/catalog";
import { formatPrice } from "@/lib/format";
import { orderStatusTone } from "@/lib/order-status";
import { cn } from "@/lib/utils";

export type AdminSectionId =
  | "overview"
  | "orders"
  | "products"
  | "categories"
  | "inventory"
  | "customers"
  | "reviews"
  | "coupons"
  | "content";

export function useAdminData<T>(path: string) {
  const [data, setData] = useState<T | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState("");

  const reload = useCallback(async () => {
    setLoading(true);

    try {
      const response = await authorizedRequest<T>(path);
      setData(response);
      setError("");
    } catch (caught) {
      setError(
        caught instanceof ApiError
          ? caught.message
          : "We could not load this section. Please try again.",
      );
    } finally {
      setLoading(false);
    }
  }, [path]);

  useEffect(() => {
    // reload only updates state after its first await.
    // eslint-disable-next-line react-hooks/set-state-in-effect
    void reload();
  }, [reload]);

  return { data, loading, error, reload };
}

export function AdminLoading({ label = "Loading..." }: { label?: string }) {
  return (
    <div className="flex items-center justify-center rounded-2xl border border-border/60 bg-card px-4 py-12">
      <span className="flex items-center gap-2 text-[12px] font-medium text-muted-foreground">
        <Loader2 className="size-4 animate-spin text-forest" />
        {label}
      </span>
    </div>
  );
}

export function AdminError({
  message,
  onRetry,
}: {
  message: string;
  onRetry?: () => void;
}) {
  return (
    <div className="flex flex-wrap items-center justify-between gap-3 rounded-2xl border border-clay/20 bg-clay/5 px-4 py-3 text-[11.5px] font-medium text-clay">
      <span className="flex items-start gap-2">
        <AlertCircle className="mt-0.5 size-4 shrink-0" />
        {message}
      </span>
      {onRetry ? (
        <button
          type="button"
          onClick={onRetry}
          className="rounded-full bg-clay/10 px-3 py-1.5 text-[10.5px] font-semibold transition-colors hover:bg-clay/15"
        >
          Retry
        </button>
      ) : null}
    </div>
  );
}

export function AdminEmpty({
  title,
  description,
}: {
  title: string;
  description: string;
}) {
  return (
    <div className="rounded-2xl border border-dashed border-forest/15 bg-card/60 px-5 py-12 text-center">
      <p className="font-display text-lg font-semibold text-forest-deep">{title}</p>
      <p className="mx-auto mt-1 max-w-md text-[11.5px] leading-5 text-muted-foreground">
        {description}
      </p>
    </div>
  );
}

export function AdminPanelCard({
  title,
  description,
  action,
  children,
  className,
}: {
  title?: string;
  description?: string;
  action?: ReactNode;
  children: ReactNode;
  className?: string;
}) {
  return (
    <section
      className={cn(
        "rounded-[1.6rem] border border-border/70 bg-card p-4 shadow-xs sm:p-5",
        className,
      )}
    >
      {title || action ? (
        <div className="flex flex-wrap items-start justify-between gap-3">
          <div>
            {title ? (
              <h2 className="font-display text-xl font-semibold text-forest-deep">
                {title}
              </h2>
            ) : null}
            {description ? (
              <p className="mt-0.5 text-[11.5px] text-muted-foreground">
                {description}
              </p>
            ) : null}
          </div>
          {action}
        </div>
      ) : null}
      <div className={title || action ? "mt-4" : ""}>{children}</div>
    </section>
  );
}

export function AdminStat({
  label,
  value,
  hint,
  tone = "forest",
}: {
  label: string;
  value: ReactNode;
  hint?: string;
  tone?: "forest" | "clay" | "gold" | "sky";
}) {
  const tones = {
    forest: "text-forest",
    clay: "text-clay",
    gold: "text-forest-deep",
    sky: "text-sky-700",
  } as const;

  return (
    <div className="rounded-[1.4rem] border border-border/70 bg-card p-4 shadow-xs">
      <span
        className={cn(
          "inline-flex size-2 rounded-full",
          tone === "forest"
            ? "bg-forest"
            : tone === "clay"
              ? "bg-clay"
              : tone === "gold"
                ? "bg-gold"
                : "bg-sky-500",
        )}
      />
      <p className="mt-2 text-[10px] font-bold uppercase tracking-[0.14em] text-muted-foreground">
        {label}
      </p>
      <p className={cn("mt-1 font-display text-2xl font-semibold", tones[tone])}>
        {value}
      </p>
      {hint ? (
        <p className="mt-0.5 text-[10.5px] text-muted-foreground">{hint}</p>
      ) : null}
    </div>
  );
}

export function AdminTable({
  headings,
  children,
}: {
  headings: string[];
  children: ReactNode;
}) {
  return (
    <div>
      <div className="overflow-x-auto overscroll-x-contain rounded-xl border border-border/60 [-webkit-overflow-scrolling:touch]">
        <table className="w-full min-w-[680px] border-collapse text-left">
          <thead>
            <tr className="border-b border-border/60 bg-sand/40">
              {headings.map((heading) => (
                <th
                  key={heading}
                  className="whitespace-nowrap px-3 py-2.5 text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground"
                >
                  {heading}
                </th>
              ))}
            </tr>
          </thead>
          <tbody className="divide-y divide-border/50">{children}</tbody>
        </table>
      </div>
      <p className="mt-1.5 text-[9px] font-medium text-muted-foreground sm:hidden">
        Swipe sideways to see every column.
      </p>
    </div>
  );
}

export function StatusBadge({ status }: { status: string }) {
  return (
    <span
      className={cn(
        "inline-flex whitespace-nowrap rounded-full px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em]",
        orderStatusTone(status),
      )}
    >
      {status.replaceAll("_", " ")}
    </span>
  );
}

export function Money({ paisa }: { paisa: number | null | undefined }) {
  const locale = useLocale() as Locale;

  if (paisa === null || paisa === undefined) {
    return <span className="text-muted-foreground">—</span>;
  }

  return <>{formatPrice(paisa, locale)}</>;
}

export function AdminSearch({
  value,
  onChange,
  onSubmit,
  placeholder,
}: {
  value: string;
  onChange: (value: string) => void;
  onSubmit: () => void;
  placeholder: string;
}) {
  return (
    <form
      onSubmit={(event) => {
        event.preventDefault();
        onSubmit();
      }}
      className="flex w-full items-center gap-2 sm:w-auto"
    >
      <input
        value={value}
        onChange={(event) => onChange(event.target.value)}
        placeholder={placeholder}
        className="h-9 w-full min-w-0 rounded-full border border-border/80 bg-background px-3.5 text-[11.5px] outline-none transition focus-visible:border-forest/40 focus-visible:ring-3 focus-visible:ring-forest/10 sm:w-56"
      />
      <button
        type="submit"
        className="h-9 shrink-0 rounded-full bg-forest px-4 text-[10.5px] font-semibold text-cream transition-colors hover:bg-forest-deep"
      >
        Search
      </button>
    </form>
  );
}
