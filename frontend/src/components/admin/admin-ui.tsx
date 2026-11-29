"use client";

import { AlertCircle, Loader2 } from "lucide-react";
import { useLocale } from "next-intl";
import {
  useCallback,
  useEffect,
  useState,
  type ReactNode,
} from "react";

import { Alert, AlertDescription } from "@/components/ui/alert";
import { Badge } from "@/components/ui/badge";
import { Button } from "@/components/ui/button";
import { Card, CardContent } from "@/components/ui/card";
import { Input } from "@/components/ui/input";
import {
  Table,
  TableBody,
  TableHead,
  TableHeader,
  TableRow,
} from "@/components/ui/table";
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
    <Card className="border-border/70 py-0 shadow-xs">
      <CardContent className="flex items-center justify-center gap-2 p-10 text-[12px] font-medium text-muted-foreground">
        <Loader2 className="size-4 animate-spin text-forest" />
        {label}
      </CardContent>
    </Card>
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
    <Alert variant="destructive">
      <AlertCircle className="mt-0.5 size-4 shrink-0" />
      <div className="flex flex-1 flex-wrap items-center justify-between gap-2">
        <AlertDescription>{message}</AlertDescription>
        {onRetry ? (
          <Button
            type="button"
            variant="ghost"
            size="sm"
            onClick={onRetry}
            className="h-7 rounded-full px-3 text-[10.5px] text-clay hover:bg-clay/10"
          >
            Retry
          </Button>
        ) : null}
      </div>
    </Alert>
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
    <Card className={cn("gap-0 border-border/70 py-0 shadow-xs", className)}>
      <CardContent className="p-4 sm:p-5">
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
      </CardContent>
    </Card>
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
    <Card className="border-border/70 py-0 shadow-xs">
      <CardContent className="p-4">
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
      </CardContent>
    </Card>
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
      <div className="overflow-hidden rounded-xl border border-border/60">
        <Table className="min-w-[680px]">
          <TableHeader>
            <TableRow className="border-border/60 bg-sand/40 hover:bg-sand/40">
              {headings.map((heading) => (
                <TableHead key={heading}>{heading}</TableHead>
              ))}
            </TableRow>
          </TableHeader>
          <TableBody>{children}</TableBody>
        </Table>
      </div>
      <p className="mt-1.5 text-[9px] font-medium text-muted-foreground sm:hidden">
        Swipe sideways to see every column.
      </p>
    </div>
  );
}

export function StatusBadge({ status }: { status: string }) {
  return (
    <Badge
      variant="outline"
      className={cn(
        "h-5 border-transparent px-2 text-[9px] font-bold uppercase tracking-[0.08em]",
        orderStatusTone(status),
      )}
    >
      {status.replaceAll("_", " ")}
    </Badge>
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
      <Input
        value={value}
        onChange={(event) => onChange(event.target.value)}
        placeholder={placeholder}
        className="h-9 w-full min-w-0 rounded-full bg-background px-3.5 text-[11.5px] sm:w-56"
      />
      <Button
        type="submit"
        size="sm"
        className="h-9 shrink-0 rounded-full px-4 text-[10.5px]"
      >
        Search
      </Button>
    </form>
  );
}
