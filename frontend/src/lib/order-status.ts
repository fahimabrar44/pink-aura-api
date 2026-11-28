const statusKeys = [
  "pending",
  "confirmed",
  "processing",
  "shipped",
  "delivered",
  "cancelled",
  "return_requested",
  "returned",
  "refunded",
] as const;

export type OrderStatusKey = (typeof statusKeys)[number];

export function orderStatusKey(status: string): OrderStatusKey {
  return (statusKeys as readonly string[]).includes(status)
    ? (status as OrderStatusKey)
    : "pending";
}

export function orderStatusTone(status: string): string {
  switch (status) {
    case "delivered":
      return "bg-emerald-600/10 text-emerald-700";
    case "shipped":
      return "bg-sky-600/10 text-sky-700";
    case "cancelled":
    case "returned":
    case "refunded":
      return "bg-clay/10 text-clay";
    case "confirmed":
    case "processing":
      return "bg-gold/20 text-forest-deep";
    default:
      return "bg-forest/8 text-forest/70";
  }
}
