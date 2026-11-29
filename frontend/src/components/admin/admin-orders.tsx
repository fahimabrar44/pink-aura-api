"use client";

import { Loader2, Printer, X } from "lucide-react";
import { useState } from "react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminSearch,
  AdminTable,
  Money,
  StatusBadge,
  useAdminData,
} from "@/components/admin/admin-ui";
import {
  ApiError,
  type AdminOrder,
  type AdminOrderDetail,
  type PaginatedResponse,
} from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { cn } from "@/lib/utils";

const statuses = [
  "all",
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

const actionLabels: Record<string, string> = {
  confirmed: "Confirm",
  processing: "Start processing",
  shipped: "Ship",
  delivered: "Deliver",
  cancelled: "Cancel",
  return_requested: "Request return",
  returned: "Mark returned",
  refunded: "Refund",
};

function nextActions(status: string): string[] {
  switch (status) {
    case "pending":
      return ["confirmed", "cancelled"];
    case "confirmed":
      return ["processing", "shipped", "cancelled"];
    case "processing":
      return ["shipped", "cancelled"];
    case "shipped":
      return ["delivered", "return_requested"];
    case "delivered":
      return ["return_requested"];
    case "return_requested":
      return ["returned"];
    case "returned":
      return ["refunded"];
    default:
      return [];
  }
}

function escapeHtml(value: unknown) {
  return String(value ?? "")
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
}

function addressOf(order: AdminOrderDetail, key: string) {
  const value = order.shipping_address?.[key];
  return typeof value === "string" ? value : "";
}

function moneyText(value: number) {
  return `₹${(value / 100).toFixed(2)}`;
}

function printOrder(order: AdminOrderDetail, mode: "invoice" | "label") {
  const win = window.open("", "_blank", "width=900,height=1000");

  if (!win) {
    window.alert("Please allow pop-ups to print this order.");
    return;
  }

  const address = [
    addressOf(order, "address_line"),
    addressOf(order, "thana"),
    addressOf(order, "district"),
    addressOf(order, "division"),
  ]
    .filter(Boolean)
    .join(", ");

  const items = order.items
    .map(
      (item) => `<tr>
        <td>${escapeHtml(item.product_name)}<br><small>${escapeHtml(item.variant_name)} · ${escapeHtml(item.sku)}</small></td>
        <td style="text-align:center">${item.quantity}</td>
        <td style="text-align:right">${moneyText(item.unit_price)}</td>
        <td style="text-align:right">${moneyText(item.line_total)}</td>
      </tr>`,
    )
    .join("");

  const invoice = `<!doctype html><html><head><meta charset="utf-8"><title>Invoice ${escapeHtml(order.order_number)}</title>
  <style>
    @page{size:A4;margin:12mm}
    body{font-family:Arial,sans-serif;color:#55182a;margin:0;padding:24px}
    h1{font-size:28px;margin:0} h2{font-size:16px;margin:24px 0 8px}
    .brand{font-size:12px;letter-spacing:2px;text-transform:uppercase;color:#b76e79}
    .meta{display:grid;grid-template-columns:1fr 1fr;gap:16px;margin-top:20px}
    .box{border:1px solid #ddd;border-radius:10px;padding:12px}
    table{width:100%;border-collapse:collapse;margin-top:12px}
    th{border-bottom:1px solid #999;text-align:left;font-size:11px;padding:8px}
    td{border-bottom:1px solid #eee;padding:8px;font-size:12px;vertical-align:top}
    .totals{margin-left:auto;margin-top:16px;width:280px}
    .totals div{display:flex;justify-content:space-between;padding:5px 0}
    .total{border-top:2px solid #55182a;font-weight:bold;font-size:16px;margin-top:6px;padding-top:8px}
    .note{margin-top:18px;font-size:11px;color:#666}
  </style></head><body>
  <div class="brand">Pink Aura Wellness · Wellness, Beauty & Care</div>
  <h1>Order invoice</h1>
  <p>${escapeHtml(order.order_number)} · ${new Date(order.placed_at).toLocaleString("en-GB")}</p>
  <div class="meta">
    <div class="box"><strong>Customer</strong><br>${escapeHtml(order.customer_name || addressOf(order, "recipient"))}<br>${escapeHtml(order.customer_phone || addressOf(order, "phone"))}<br>${escapeHtml(order.customer_email || "")}</div>
    <div class="box"><strong>Delivery address</strong><br>${escapeHtml(address)}${addressOf(order, "postcode") ? ` - ${escapeHtml(addressOf(order, "postcode"))}` : ""}</div>
  </div>
  <h2>Items</h2>
  <table><thead><tr><th>Product</th><th style="text-align:center">Qty</th><th style="text-align:right">Unit</th><th style="text-align:right">Line</th></tr></thead><tbody>${items}</tbody></table>
  <div class="totals">
    <div><span>Subtotal</span><span>${moneyText(order.subtotal)}</span></div>
    <div><span>Delivery</span><span>${moneyText(order.shipping_fee)}</span></div>
    ${order.discount ? `<div><span>Discount</span><span>-${moneyText(order.discount)}</span></div>` : ""}
    <div class="total"><span>Total</span><span>${moneyText(order.total)}</span></div>
  </div>
  <p class="note">Payment: ${escapeHtml(order.payment_provider || "COD")} · Status: ${escapeHtml(order.status)}. ${order.customer_note ? `Note: ${escapeHtml(order.customer_note)}` : ""}</p>
  </body></html>`;

  const label = `<!doctype html><html><head><meta charset="utf-8"><title>Label ${escapeHtml(order.order_number)}</title>
  <style>
    @page{size:100mm 150mm;margin:6mm}
    body{font-family:Arial,sans-serif;color:#111;margin:0;padding:8px}
    .brand{font-size:10px;letter-spacing:1.5px;text-transform:uppercase}
    h1{font-size:26px;margin:6px 0 2px}
    .cod{font-size:28px;font-weight:bold;border:2px solid #111;padding:8px;text-align:center;margin:10px 0}
    .box{border:1px solid #111;border-radius:6px;padding:8px;margin:6px 0;font-size:12px;line-height:1.45}
    .small{font-size:10px;color:#555}
  </style></head><body>
  <div class="brand">Pink Aura Wellness · COD shipping label</div>
  <h1>${escapeHtml(order.order_number)}</h1>
  <div class="cod">COD ${moneyText(order.total)}</div>
  <div class="box"><strong>Deliver to</strong><br>${escapeHtml(addressOf(order, "recipient") || order.customer_name || "")}<br>${escapeHtml(addressOf(order, "phone") || order.customer_phone || "")}<br>${escapeHtml(address)}</div>
  <div class="box"><strong>Items:</strong> ${order.items_count ?? order.items.reduce((sum, item) => sum + item.quantity, 0)} · <strong>Status:</strong> ${escapeHtml(order.status)}<br><span class="small">${new Date(order.placed_at).toLocaleDateString("en-GB")}</span></div>
  </body></html>`;

  win.document.open();
  win.document.write(mode === "invoice" ? invoice : label);
  win.document.close();
  win.onload = () => {
    win.focus();
    win.print();
  };
}

export function AdminOrders() {
  const [status, setStatus] = useState<(typeof statuses)[number]>("all");
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");
  const [busyId, setBusyId] = useState("");
  const [actionError, setActionError] = useState("");
  const [detail, setDetail] = useState<AdminOrderDetail | null>(null);
  const [detailLoading, setDetailLoading] = useState(false);

  const params = new URLSearchParams({ limit: "50" });

  if (status !== "all") {
    params.set("status", status);
  }
  if (query) {
    params.set("q", query);
  }

  const { data, loading, error, reload } = useAdminData<
    PaginatedResponse<"orders", AdminOrder>
  >(`/admin/orders?${params.toString()}`);

  const orders = data?.orders ?? [];

  async function changeStatus(order: AdminOrder, target: string) {
    if (
      target === "cancelled" &&
      !window.confirm(`Cancel order ${order.order_number}?`)
    ) {
      return;
    }

    setBusyId(order.id);
    setActionError("");

    try {
      await authorizedRequest(`/admin/orders/${order.id}/status`, {
        method: "PATCH",
        body: { status: target, note: `Admin panel: ${target}` },
      });
      await reload();
      if (detail?.id === order.id) {
        await showDetail(order.id);
      }
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not update this order.",
      );
    } finally {
      setBusyId("");
    }
  }

  async function showDetail(id: string) {
    setDetailLoading(true);
    setActionError("");

    try {
      const response = await authorizedRequest<{ order: AdminOrderDetail }>(
        `/admin/orders/${id}`,
      );
      setDetail(response.order);
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not load this order.",
      );
    } finally {
      setDetailLoading(false);
    }
  }

  return (
    <div className="space-y-3">
      <div className="flex flex-wrap items-center justify-between gap-2">
        <div className="flex flex-wrap gap-1 overflow-x-auto">
          {statuses.map((value) => (
            <button
              key={value}
              type="button"
              onClick={() => setStatus(value)}
              className={cn(
                "shrink-0 rounded-full px-3 py-1.5 text-[10.5px] font-semibold capitalize transition-colors",
                status === value
                  ? "bg-forest text-cream"
                  : "border border-border/70 bg-card text-forest/65 hover:text-forest",
              )}
            >
              {value.replaceAll("_", " ")}
            </button>
          ))}
        </div>
        <AdminSearch
          value={search}
          onChange={setSearch}
          onSubmit={() => setQuery(search.trim())}
          placeholder="Order number, customer..."
        />
      </div>

      {actionError && !detail ? <AdminError message={actionError} /> : null}
      {error ? <AdminError message={error} onRetry={reload} /> : null}

      <AdminPanelCard
        title="Orders"
        description={`${data?.total ?? 0} order${data?.total === 1 ? "" : "s"} matching this view.`}
      >
        {loading && orders.length === 0 ? (
          <AdminLoading label="Loading orders..." />
        ) : orders.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No orders match this filter.
          </p>
        ) : (
          <AdminTable
            headings={[
              "Order",
              "Customer",
              "Items",
              "Total",
              "Status",
              "Placed",
              "Actions",
            ]}
          >
            {orders.map((order) => {
              const actions = nextActions(order.status);
              const isBusy = busyId === order.id;

              return (
                <tr key={order.id} className="bg-card">
                  <td className="whitespace-nowrap px-3 py-2.5 text-[11.5px] font-semibold text-forest-deep">
                    {order.order_number}
                  </td>
                  <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                    <span className="block text-forest-deep">
                      {order.customer_name || "Guest"}
                    </span>
                    <span className="block">
                      {order.customer_phone ?? order.customer_email ?? ""}
                    </span>
                  </td>
                  <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                    {order.items_count}
                  </td>
                  <td className="whitespace-nowrap px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                    <Money paisa={order.total} />
                  </td>
                  <td className="px-3 py-2.5">
                    <StatusBadge status={order.status} />
                  </td>
                  <td className="whitespace-nowrap px-3 py-2.5 text-[10.5px] text-muted-foreground">
                    {new Date(order.placed_at).toLocaleString("en-GB", {
                      day: "2-digit",
                      month: "short",
                      year: "numeric",
                      hour: "2-digit",
                      minute: "2-digit",
                      hour12: false,
                    })}
                  </td>
                  <td className="px-3 py-2.5">
                    {isBusy ? (
                      <Loader2 className="size-3.5 animate-spin text-forest" />
                    ) : (
                      <div className="flex flex-wrap gap-1">
                        <button
                          type="button"
                          onClick={() => void showDetail(order.id)}
                          className="rounded-full bg-forest px-2 py-1 text-[9.5px] font-semibold text-cream hover:bg-forest-deep"
                        >
                          View
                        </button>
                        {actions.map((target) => (
                          <button
                            key={target}
                            type="button"
                            onClick={() => void changeStatus(order, target)}
                            className={cn(
                              "rounded-full px-2 py-1 text-[9.5px] font-semibold transition-colors",
                              target === "cancelled" ||
                                target === "return_requested"
                                ? "bg-clay/10 text-clay hover:bg-clay/15"
                                : "bg-forest/8 text-forest hover:bg-forest/15",
                            )}
                          >
                            {actionLabels[target] ?? target}
                          </button>
                        ))}
                      </div>
                    )}
                  </td>
                </tr>
              );
            })}
          </AdminTable>
        )}
      </AdminPanelCard>

      {detail || detailLoading ? (
        <div className="fixed inset-0 z-[70] flex items-end justify-center bg-forest-deep/55 p-0 backdrop-blur-sm sm:items-center sm:p-6">
          <div className="max-h-[92dvh] w-full max-w-3xl overflow-y-auto rounded-t-[2rem] bg-background shadow-2xl sm:rounded-[2rem]">
            <div className="sticky top-0 z-10 flex items-center justify-between gap-3 border-b border-border/70 bg-background/95 px-5 py-4 backdrop-blur">
              <div>
                <p className="text-[9.5px] font-bold uppercase tracking-[0.18em] text-clay">
                  Order detail
                </p>
                <h2 className="font-display text-xl font-semibold text-forest-deep">
                  {detail?.order_number ?? "Loading..."}
                </h2>
              </div>
              <div className="flex items-center gap-1.5">
                {detail ? (
                  <>
                    <button
                      type="button"
                      onClick={() => printOrder(detail, "invoice")}
                      className="inline-flex h-8 items-center gap-1 rounded-full bg-forest px-3 text-[10px] font-semibold text-cream hover:bg-forest-deep"
                    >
                      <Printer className="size-3" />
                      Invoice
                    </button>
                    <button
                      type="button"
                      onClick={() => printOrder(detail, "label")}
                      className="inline-flex h-8 items-center gap-1 rounded-full bg-gold px-3 text-[10px] font-semibold text-forest-deep hover:bg-gold/80"
                    >
                      <Printer className="size-3" />
                      Label
                    </button>
                  </>
                ) : null}
                <button
                  type="button"
                  onClick={() => setDetail(null)}
                  className="flex size-8 items-center justify-center rounded-full border border-border/70 text-muted-foreground hover:text-forest"
                  aria-label="Close order detail"
                >
                  <X className="size-4" />
                </button>
              </div>
            </div>

            {detailLoading && !detail ? (
              <div className="p-6">
                <AdminLoading label="Loading order..." />
              </div>
            ) : detail ? (
              <div className="space-y-4 p-5">
                <div className="flex flex-wrap items-center gap-2">
                  <StatusBadge status={detail.status} />
                  <span className="rounded-full bg-forest/8 px-2 py-0.5 text-[9px] font-bold uppercase tracking-[0.08em] text-forest">
                    {detail.payment_provider ?? "cod"}
                  </span>
                  <span className="text-[10.5px] text-muted-foreground">
                    {new Date(detail.placed_at).toLocaleString("en-GB")}
                  </span>
                </div>

                <div className="grid gap-3 sm:grid-cols-2">
                  <div className="rounded-2xl border border-border/70 bg-card p-3.5">
                    <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                      Customer
                    </p>
                    <p className="mt-1 text-[12px] font-semibold text-forest-deep">
                      {detail.customer_name || addressOf(detail, "recipient")}
                    </p>
                    <p className="text-[11px] text-muted-foreground">
                      {detail.customer_phone || addressOf(detail, "phone")}
                    </p>
                    <p className="text-[11px] text-muted-foreground">
                      {detail.customer_email || "No email"}
                    </p>
                  </div>
                  <div className="rounded-2xl border border-border/70 bg-card p-3.5">
                    <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                      Delivery address
                    </p>
                    <p className="mt-1 text-[11px] leading-5 text-forest-deep">
                      {addressOf(detail, "address_line")}
                      {addressOf(detail, "thana") ? `, ${addressOf(detail, "thana")}` : ""}
                      {addressOf(detail, "district") ? `, ${addressOf(detail, "district")}` : ""}
                      {addressOf(detail, "division") ? `, ${addressOf(detail, "division")}` : ""}
                      {addressOf(detail, "postcode") ? ` - ${addressOf(detail, "postcode")}` : ""}
                    </p>
                  </div>
                </div>

                <AdminTable headings={["Item", "Qty", "Unit", "Line"]}>
                  {detail.items.map((item) => (
                    <tr key={item.id} className="bg-card">
                      <td className="px-3 py-2.5">
                        <span className="block text-[11.5px] font-semibold text-forest-deep">
                          {item.product_name}
                        </span>
                        <span className="block text-[10px] text-muted-foreground">
                          {item.variant_name}
                        </span>
                      </td>
                      <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                        {item.quantity}
                      </td>
                      <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                        <Money paisa={item.unit_price} />
                      </td>
                      <td className="px-3 py-2.5 text-[11px] font-semibold text-forest-deep">
                        <Money paisa={item.line_total} />
                      </td>
                    </tr>
                  ))}
                </AdminTable>

                <div className="ml-auto w-full max-w-xs space-y-1.5 rounded-2xl border border-border/70 bg-card p-3.5 text-[11.5px]">
                  <div className="flex justify-between gap-4">
                    <span className="text-muted-foreground">Subtotal</span>
                    <Money paisa={detail.subtotal} />
                  </div>
                  <div className="flex justify-between gap-4">
                    <span className="text-muted-foreground">Delivery</span>
                    <Money paisa={detail.shipping_fee} />
                  </div>
                  {detail.discount ? (
                    <div className="flex justify-between gap-4 text-clay">
                      <span>Discount</span>
                      <span>-<Money paisa={detail.discount} /></span>
                    </div>
                  ) : null}
                  <div className="flex justify-between gap-4 border-t border-border/70 pt-2 text-sm font-bold text-forest-deep">
                    <span>Total</span>
                    <Money paisa={detail.total} />
                  </div>
                </div>

                {detail.customer_note ? (
                  <p className="rounded-2xl bg-sand/50 px-3.5 py-2.5 text-[11px] leading-5 text-forest/75">
                    <strong>Note:</strong> {detail.customer_note}
                  </p>
                ) : null}

                {detail.status_history.length > 0 ? (
                  <div>
                    <p className="text-[9.5px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                      Timeline
                    </p>
                    <ul className="mt-2 space-y-1.5">
                      {detail.status_history.map((event, index) => (
                        <li
                          key={`${event.to_status}-${index}`}
                          className="flex items-center justify-between gap-3 rounded-xl bg-card px-3 py-2 text-[10.5px]"
                        >
                          <span className="font-semibold text-forest-deep">
                            {event.from_status ? `${event.from_status} → ` : ""}
                            {event.to_status}
                          </span>
                          <span className="text-muted-foreground">
                            {new Date(event.created_at).toLocaleString("en-GB")}
                          </span>
                        </li>
                      ))}
                    </ul>
                  </div>
                ) : null}
              </div>
            ) : null}
          </div>
        </div>
      ) : null}
    </div>
  );
}
