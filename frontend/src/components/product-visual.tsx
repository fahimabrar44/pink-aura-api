import type { ProductKind, ProductTone } from "@/lib/catalog";
import { cn } from "@/lib/utils";

const toneBackground: Record<ProductTone, string> = {
  sage: "bg-gradient-to-br from-[#d3e7d5] via-[#e3f0e1] to-[#c9dfca]",
  rose: "bg-gradient-to-br from-[#f1d4c9] via-[#f9e7e0] to-[#eac9bd]",
  amber: "bg-gradient-to-br from-[#efdcb6] via-[#f7ebd2] to-[#e8d1a6]",
  sky: "bg-gradient-to-br from-[#d1e4ea] via-[#e4eff2] to-[#c6dde4]",
  lavender: "bg-gradient-to-br from-[#e2d9ec] via-[#ede6f3] to-[#d6cbe4]",
};

const productBox: Record<ProductKind, string> = {
  bottle: "h-[72%] aspect-[0.44]",
  jar: "h-[58%] aspect-[1.12]",
  tube: "h-[70%] aspect-[0.46]",
  pouch: "h-[68%] aspect-[0.8]",
  dropper: "h-[62%] aspect-[0.46]",
};

function PackLabel({
  label,
  subtitle,
  inverted = false,
}: {
  label: string;
  subtitle: string;
  inverted?: boolean;
}) {
  return (
    <div
      className={cn(
        "mt-[7%] flex w-[82%] flex-col items-center rounded-[2px] px-[6%] py-[7%] text-center",
        inverted
          ? "bg-cream/85 ring-1 ring-forest/10"
          : "bg-forest",
      )}
    >
      <span
        className={cn(
          "text-[7px] font-bold uppercase leading-[1.25] tracking-[0.07em]",
          inverted ? "text-forest" : "text-cream",
        )}
      >
        {label}
      </span>
      <span
        className={cn(
          "mt-[3px] h-px w-6",
          inverted ? "bg-forest/20" : "bg-cream/25",
        )}
      />
      <span
        className={cn(
          "mt-[3px] text-[4.5px] font-medium uppercase tracking-[0.16em]",
          inverted ? "text-forest/55" : "text-cream/55",
        )}
      >
        {subtitle}
      </span>
    </div>
  );
}

function Bottle({ label }: { label: string }) {
  return (
    <>
      <div className="h-[7%] w-[44%] rounded-t-[4px] bg-forest-deep shadow-sm" />
      <div className="h-[5%] w-[29%] bg-white/55" />
      <div className="relative flex w-full flex-1 flex-col items-center overflow-hidden rounded-[0.7rem] bg-gradient-to-r from-[#fbfaf5] via-white to-[#e9e7de] shadow-[inset_-10px_0_16px_rgba(27,61,46,0.05),inset_2px_0_5px_#ffffff]">
        <div className="absolute inset-y-0 left-[10%] w-[7%] rounded-full bg-white/70 blur-[1px]" />
        <span className="mt-[7%] text-[5px] font-bold uppercase tracking-[0.24em] text-forest/30">
          Cross Cart
        </span>
        <PackLabel label={label} subtitle="Dietary Supplement" />
        <span className="mb-[7%] mt-auto text-[4.5px] font-semibold uppercase tracking-[0.18em] text-forest/35">
          60 Softgels
        </span>
      </div>
    </>
  );
}

function Dropper({ label }: { label: string }) {
  return (
    <>
      <div className="h-[5%] w-[15%] rounded-t-full bg-forest-deep" />
      <div className="h-[7%] w-[23%] rounded-[2px] bg-forest-deep shadow-sm" />
      <div className="relative flex w-full flex-1 flex-col items-center overflow-hidden rounded-[0.6rem] bg-gradient-to-r from-[#f1e2cc] via-[#fbf2e3] to-[#e5d2b6] shadow-[inset_-8px_0_14px_rgba(96,69,35,0.08),inset_2px_0_5px_#ffffff]">
        <div className="absolute inset-y-0 left-[12%] w-[6%] rounded-full bg-white/35 blur-[1px]" />
        <span className="mt-[8%] text-[5px] font-bold uppercase tracking-[0.24em] text-forest/35">
          Cross Cart
        </span>
        <PackLabel label={label} subtitle="Facial Serum" inverted />
        <span className="mb-[7%] mt-auto text-[4.5px] font-semibold uppercase tracking-[0.18em] text-forest/40">
          30 ml
        </span>
      </div>
    </>
  );
}

function Jar({ label }: { label: string }) {
  return (
    <>
      <div className="relative h-[15%] w-[82%] overflow-hidden rounded-t-[5px] rounded-b-[2px] bg-forest-deep shadow-sm">
        <div className="absolute inset-0 flex items-center justify-around px-[4%] opacity-15">
          {Array.from({ length: 9 }).map((_, index) => (
            <span key={index} className="h-full w-px bg-cream" />
          ))}
        </div>
      </div>
      <div className="relative flex w-full flex-1 flex-col items-center overflow-hidden rounded-b-[0.7rem] rounded-t-[0.2rem] bg-gradient-to-r from-[#fbfaf5] via-white to-[#e9e7de] shadow-[inset_-10px_0_16px_rgba(27,61,46,0.05),inset_2px_0_5px_#ffffff]">
        <div className="absolute inset-y-0 left-[10%] w-[7%] rounded-full bg-white/70 blur-[1px]" />
        <span className="mt-[6%] text-[5px] font-bold uppercase tracking-[0.24em] text-forest/30">
          Cross Cart
        </span>
        <PackLabel label={label} subtitle="Daily Nutrition" />
        <span className="mb-[6%] mt-auto text-[4.5px] font-semibold uppercase tracking-[0.18em] text-forest/35">
          90 Capsules
        </span>
      </div>
    </>
  );
}

function Tube({ label }: { label: string }) {
  return (
    <>
      <div className="h-[2.5%] w-[72%] rounded-full bg-forest/20" />
      <div className="relative mt-[2%] flex w-full flex-1 flex-col items-center overflow-hidden rounded-t-[1.6rem] rounded-b-[0.3rem] bg-gradient-to-r from-[#fbfaf5] via-white to-[#e9e7de] shadow-[inset_-8px_0_14px_rgba(27,61,46,0.05),inset_2px_0_5px_#ffffff]">
        <div className="absolute inset-y-0 left-[12%] w-[6%] rounded-full bg-white/70 blur-[1px]" />
        <span className="mt-[10%] text-[5px] font-bold uppercase tracking-[0.24em] text-forest/30">
          Cross Cart
        </span>
        <PackLabel label={label} subtitle="Gentle Care" />
        <span className="mb-[7%] mt-auto text-[4.5px] font-semibold uppercase tracking-[0.18em] text-forest/35">
          150 ml
        </span>
      </div>
      <div className="h-[7%] w-[43%] rounded-b-[4px] bg-forest-deep shadow-sm" />
    </>
  );
}

function Pouch({ label }: { label: string }) {
  return (
    <div className="relative flex w-full flex-1 flex-col items-center overflow-hidden rounded-[0.55rem] rounded-t-[0.25rem] bg-gradient-to-br from-[#fbfaf5] via-white to-[#e7e3d8] shadow-[inset_-10px_0_16px_rgba(27,61,46,0.05),inset_2px_0_5px_#ffffff]">
      <div className="mt-[4%] h-[2px] w-[74%] rounded-full bg-forest/15" />
      <div className="mt-[2%] h-[5px] w-[14px] rounded-full border border-forest/15" />
      <span className="mt-[4%] text-[5px] font-bold uppercase tracking-[0.24em] text-forest/30">
        Cross Cart
      </span>
      <PackLabel label={label} subtitle="Wellness Blend" />
      <span className="mb-[6%] mt-auto text-[4.5px] font-semibold uppercase tracking-[0.18em] text-forest/35">
        200 g
      </span>
      <div className="absolute inset-y-0 right-0 w-[10%] bg-gradient-to-l from-forest/8 to-transparent" />
      <div className="absolute inset-x-0 bottom-0 h-[2px] bg-forest/10" />
    </div>
  );
}

function Botanicals() {
  return (
    <>
      <svg
        aria-hidden="true"
        viewBox="0 0 120 120"
        className="absolute -bottom-4 -right-3 size-24 text-forest/12 sm:size-32"
      >
        <path
          d="M98 116C82 92 72 72 76 44"
          fill="none"
          stroke="currentColor"
          strokeLinecap="round"
          strokeWidth="1.4"
        />
        <path
          d="M78 66c-12-2-20-10-23-22 13 0 21 8 23 22ZM82 84c-11 0-19-6-23-16 11-1 20 5 23 16ZM74 48c8-8 18-9 28-4-5 10-14 14-28 4Z"
          fill="none"
          stroke="currentColor"
          strokeLinecap="round"
          strokeLinejoin="round"
          strokeWidth="1.3"
        />
      </svg>
      <svg
        aria-hidden="true"
        viewBox="0 0 100 100"
        className="absolute -left-5 top-[16%] size-20 text-forest/8"
      >
        <circle
          cx="50"
          cy="50"
          r="34"
          fill="none"
          stroke="currentColor"
          strokeDasharray="2 6"
          strokeWidth="1.2"
        />
      </svg>
    </>
  );
}

export function ProductVisual({
  kind,
  tone,
  label,
  className,
}: {
  kind: ProductKind;
  tone: ProductTone;
  label: string;
  className?: string;
}) {
  return (
    <div
      aria-hidden="true"
      className={cn(
        "relative isolate flex items-end justify-center overflow-hidden",
        toneBackground[tone],
        className,
      )}
    >
      <div className="absolute inset-0 bg-[radial-gradient(120%_100%_at_18%_0%,rgba(255,255,255,0.28),transparent_58%)]" />
      <div className="absolute inset-x-[14%] bottom-0 top-[14%] rounded-t-[999px] bg-white/16" />
      <Botanicals />

      <div className="absolute bottom-[6%] h-3 w-[42%] rounded-[50%] bg-forest/18 blur-[7px]" />

      <div
        className={cn(
          "relative mb-[7%] flex flex-col items-center drop-shadow-[0_16px_20px_rgba(35,64,48,0.16)]",
          productBox[kind],
        )}
      >
        {kind === "bottle" && <Bottle label={label} />}
        {kind === "jar" && <Jar label={label} />}
        {kind === "tube" && <Tube label={label} />}
        {kind === "pouch" && <Pouch label={label} />}
        {kind === "dropper" && <Dropper label={label} />}
      </div>
    </div>
  );
}
