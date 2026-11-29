import * as React from "react";
import { cva, type VariantProps } from "class-variance-authority";
import { cn } from "cn";

const alertVariants = cva(
  "relative flex w-full items-start gap-2 rounded-xl border px-3.5 py-3 text-[11.5px] leading-5",
  {
    variants: {
      variant: {
        default: "border-border/70 bg-card text-foreground",
        destructive: "border-clay/20 bg-clay/5 text-clay",
        warning: "border-gold/40 bg-gold/10 text-forest-deep",
        success: "border-emerald-600/20 bg-emerald-600/5 text-emerald-800",
      },
    },
    defaultVariants: { variant: "default" },
  },
);

function Alert({
  className,
  variant,
  ...props
}: React.ComponentProps<"div"> & VariantProps<typeof alertVariants>) {
  return (
    <div
      data-slot="alert"
      role="alert"
      className={cn(alertVariants({ variant }), className)}
      {...props}
    />
  );
}

function AlertTitle({ className, ...props }: React.ComponentProps<"div">) {
  return (
    <div
      data-slot="alert-title"
      className={cn("font-semibold", className)}
      {...props}
    />
  );
}

function AlertDescription({ className, ...props }: React.ComponentProps<"div">) {
  return (
    <div
      data-slot="alert-description"
      className={cn("text-[11px] leading-5 opacity-90", className)}
      {...props}
    />
  );
}

export { Alert, AlertTitle, AlertDescription, alertVariants };
