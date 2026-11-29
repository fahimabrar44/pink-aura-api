/* eslint-disable @next/next/no-img-element */

import { ProductVisual } from "@/components/product-visual";
import type { ProductKind, ProductTone } from "@/lib/catalog";
import { cn } from "@/lib/utils";

export function ProductMedia({
  src,
  alt,
  kind,
  tone,
  label,
  className,
}: {
  src?: string | null;
  alt: string;
  kind: ProductKind;
  tone: ProductTone;
  label: string;
  className?: string;
}) {
  if (!src) {
    return (
      <ProductVisual
        kind={kind}
        tone={tone}
        label={label}
        className={className}
      />
    );
  }

  return (
    <div
      className={cn(
        "relative overflow-hidden bg-sand/40",
        className,
      )}
    >
      <img
        src={src}
        alt={alt}
        loading="lazy"
        className="h-full w-full object-cover"
      />
    </div>
  );
}
