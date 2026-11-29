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
import { Button } from "@/components/ui/button";
import { Input } from "@/components/ui/input";
import {
  ApiError,
  type AdminOrder,
  type AdminOrderDetail,
  type PaginatedResponse,
} from "@/lib/api";
import { authorizedRequest } from "@/lib/auth-store";
import { PRINT_LOGO_DATA_URL } from "@/lib/brand-assets";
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

const BRAND = {
  name: "Pink Aura Wellness",
  tagline: "Wellness · Beauty · Care",
  address: "22A, Sarat Bose Road, Ballygunge, Kolkata 700020",
  phone: "+91 98300 12345",
  email: "hello@pinkaurawellness.in",
  website: "pinkaurawellness.in",
} as const;

function moneyText(value: number) {
  return new Intl.NumberFormat("en-IN", {
    style: "currency",
    currency: "INR",
    minimumFractionDigits: 2,
  }).format(value / 100);
}

function moneyWhole(value: number) {
  return new Intl.NumberFormat("en-IN", {
    style: "currency",
    currency: "INR",
    maximumFractionDigits: 0,
  }).format(value / 100);
}

function humanStatus(value: string) {
  return value
    .replaceAll("_", " ")
    .replace(/\b\w/g, (character) => character.toUpperCase());
}

function formatDateTime(value: string) {
  const date = new Date(value);

  if (Number.isNaN(date.getTime())) {
    return "—";
  }

  return new Intl.DateTimeFormat("en-IN", {
    dateStyle: "medium",
    timeStyle: "short",
    timeZone: "Asia/Kolkata",
  }).format(date);
}

function formatDate(value: string) {
  const date = new Date(value);

  if (Number.isNaN(date.getTime())) {
    return "—";
  }

  return new Intl.DateTimeFormat("en-IN", {
    dateStyle: "medium",
    timeZone: "Asia/Kolkata",
  }).format(date);
}

function addressLines(order: AdminOrderDetail) {
  const first = addressOf(order, "address_line");
  const second = [addressOf(order, "thana"), addressOf(order, "district")]
    .filter(Boolean)
    .join(", ");
  const third = [addressOf(order, "division"), addressOf(order, "postcode")]
    .filter(Boolean)
    .join(" - ");

  return [first, second, third].filter(Boolean);
}

function printOrder(order: AdminOrderDetail, mode: "invoice" | "label") {
  const win = window.open("", "_blank", "width=980,height=1100");

  if (!win) {
    window.alert("Please allow pop-ups to print this order.");
    return;
  }

  const logoUrl = PRINT_LOGO_DATA_URL;
  const address = addressLines(order);
  const addressHtml = address.length
    ? address.map((line) => escapeHtml(line)).join("<br>")
    : "Address not provided";
  const customerName =
    order.customer_name || addressOf(order, "recipient") || "Customer";
  const customerPhone =
    order.customer_phone || addressOf(order, "phone") || "";
  const customerEmail = order.customer_email || "";
  const status = humanStatus(order.status);
  const placedAt = formatDateTime(order.placed_at);
  const placedDate = formatDate(order.placed_at);
  const itemCount =
    order.items_count ??
    order.items.reduce((total, item) => total + item.quantity, 0);
  const provider = (order.payment_provider || "cod").toLowerCase();
  const paid = order.payment_status?.toLowerCase() === "paid";
  const isCod = provider === "cod" && !paid;
  const paymentLabel = isCod
    ? "Cash on delivery"
    : paid
      ? "Prepaid"
      : provider.toUpperCase();
  const paymentState = humanStatus(
    order.payment_status || (isCod ? "pending" : "paid"),
  );
  const codBox = isCod
    ? `<div class="cod">
        <div>
          <div class="cod-label">Cash on delivery</div>
          <div class="cod-sub">Collect from customer</div>
        </div>
        <div class="cod-amount">${moneyWhole(order.total)}</div>
      </div>`
    : `<div class="cod prepaid">
        <div>
          <div class="cod-label">Prepaid order</div>
          <div class="cod-sub">Do not collect cash</div>
        </div>
        <div class="cod-amount">PAID</div>
      </div>`;

  const items = order.items.length
    ? order.items
        .map(
          (item, index) => `<tr>
            <td class="center">${index + 1}</td>
            <td>
              <div class="item-name">${escapeHtml(item.product_name)}</div>
              <div class="item-meta">${escapeHtml(
                [item.variant_name, item.sku].filter(Boolean).join(" · "),
              )}</div>
            </td>
            <td class="center">${item.quantity}</td>
            <td class="num">${moneyText(item.unit_price)}</td>
            <td class="num">${moneyText(item.line_total)}</td>
          </tr>`,
        )
        .join("")
    : `<tr><td colspan="5" class="center">No items found for this order.</td></tr>`;

  const invoice = `<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Invoice ${escapeHtml(order.order_number)}</title>
  <style>
    @page{size:A4;margin:12mm}
    :root{--ink:#3d1b27;--deep:#55182a;--rose:#b76e79;--blush:#fbeef2;--line:#ecd7de;--muted:#7a626c;--gold:#c9a227}
    *{box-sizing:border-box}
    html,body{margin:0;padding:0}
    body{font-family:"Segoe UI",Arial,sans-serif;color:var(--ink);background:#f4e8ec;font-size:10pt;line-height:1.45;-webkit-print-color-adjust:exact;print-color-adjust:exact}
    .toolbar{position:fixed;top:14px;right:14px;display:flex;gap:8px;z-index:10}
    .toolbar button{border:0;border-radius:999px;padding:9px 14px;font:600 11px "Segoe UI",Arial,sans-serif;background:var(--deep);color:#fff;cursor:pointer}
    .toolbar button+button{background:#fff;color:var(--deep);border:1px solid var(--line)}
    .page{width:210mm;min-height:297mm;margin:12mm auto;padding:14mm 15mm 12mm;background:#fff;display:flex;flex-direction:column;box-shadow:0 14px 40px rgba(85,24,42,.14)}
    .top{display:flex;align-items:flex-start;justify-content:space-between;gap:12mm}
    .brand{display:flex;align-items:center;gap:4mm}
    .brand img{width:17mm;height:17mm;object-fit:contain}
    .brand-name{font-family:Georgia,"Times New Roman",serif;font-size:19pt;font-weight:700;color:var(--deep);line-height:1}
    .brand-tag{margin-top:1.2mm;font-size:6.4pt;letter-spacing:.18em;text-transform:uppercase;color:var(--rose)}
    .doc{text-align:right;min-width:45mm}
    .doc h1{margin:0;font-family:Georgia,serif;font-size:23pt;letter-spacing:.02em;color:var(--deep);line-height:1}
    .doc .no{margin-top:1.5mm;font-size:11pt;font-weight:700}
    .doc .date{margin-top:.8mm;font-size:8pt;color:var(--muted)}
    .rule{height:1.1mm;margin:5mm 0 6mm;border-radius:999px;background:linear-gradient(90deg,var(--deep),var(--rose),var(--gold))}
    .grid{display:grid;grid-template-columns:1.15fr 1fr 1fr;gap:3.5mm}
    .card{border:1px solid var(--line);border-radius:2.5mm;padding:3.8mm;background:#fff}
    .card h2{margin:0 0 1.8mm;font-size:6.6pt;letter-spacing:.14em;text-transform:uppercase;color:var(--rose)}
    .card p{margin:0;font-size:8.8pt;line-height:1.45}
    .card p+p{margin-top:.8mm}
    .card .strong{font-weight:700;color:var(--deep)}
    .card .muted{color:var(--muted);font-size:8pt}
    table{width:100%;border-collapse:collapse;margin-top:6mm}
    thead th{padding:2.3mm 2mm;border-bottom:1px solid #e2c6d0;background:var(--blush);color:var(--deep);font-size:6.8pt;letter-spacing:.1em;text-transform:uppercase;text-align:left}
    tbody td{padding:2.5mm 2mm;border-bottom:1px solid #f2e4e8;font-size:8.8pt;vertical-align:top}
    tbody tr{page-break-inside:avoid}
    .item-name{font-weight:600;color:var(--deep)}
    .item-meta{margin-top:.5mm;font-size:7.3pt;color:var(--muted)}
    .num{text-align:right;white-space:nowrap}
    .center{text-align:center}
    .totals{width:78mm;margin:5mm 0 0 auto}
    .totals .row{display:flex;justify-content:space-between;gap:4mm;padding:1.2mm 0;font-size:8.8pt}
    .totals .row span:last-child{font-weight:600}
    .totals .total{margin-top:1.5mm;padding:2.8mm 3mm;border-radius:2mm;background:var(--deep);color:#fff;font-size:11.5pt;font-weight:700;display:flex;justify-content:space-between}
    .notes{display:grid;grid-template-columns:1.2fr 1fr;gap:3.5mm;margin-top:5mm}
    .note-box{border:1px solid var(--line);border-radius:2.5mm;padding:3.2mm;background:#fdf7f9;font-size:8pt;color:var(--muted);line-height:1.45}
    .note-box strong{color:var(--deep)}
    .badge{display:inline-block;margin-top:1.5mm;padding:.8mm 2.4mm;border-radius:999px;background:var(--blush);color:var(--deep);font-size:6.6pt;font-weight:700;letter-spacing:.08em;text-transform:uppercase}
    .signature{width:58mm;margin:12mm 0 0 auto;text-align:center;font-size:7pt;color:var(--muted)}
    .signature span{display:block;height:12mm;border-bottom:1px solid var(--line);margin-bottom:1.5mm}
    .footer{margin-top:auto;padding-top:5mm;border-top:1px solid var(--line);display:flex;justify-content:space-between;gap:4mm;font-size:7pt;color:var(--muted)}
    .footer strong{color:var(--deep)}
    @media print{body{background:#fff}.toolbar{display:none}.page{width:auto;min-height:auto;margin:0;padding:0;box-shadow:none}}
  </style></head><body>
  <div class="toolbar"><button type="button" onclick="window.print()">Print invoice</button><button type="button" onclick="window.close()">Close</button></div>
  <div class="page">
    <div class="top">
      <div class="brand">
        <img src="${logoUrl}" alt="">
        <div>
          <div class="brand-name">${BRAND.name}</div>
          <div class="brand-tag">${BRAND.tagline}</div>
        </div>
      </div>
      <div class="doc">
        <h1>INVOICE</h1>
        <div class="no">${escapeHtml(order.order_number)}</div>
        <div class="date">${escapeHtml(placedAt)}</div>
        <div class="badge">${escapeHtml(status)}</div>
      </div>
    </div>
    <div class="rule"></div>
    <div class="grid">
      <div class="card">
        <h2>Billed to</h2>
        <p class="strong">${escapeHtml(customerName)}</p>
        <p>${escapeHtml(customerPhone)}</p>
        <p class="muted">${escapeHtml(customerEmail)}</p>
      </div>
      <div class="card">
        <h2>Deliver to</h2>
        <p class="strong">${escapeHtml(addressOf(order, "recipient") || customerName)}</p>
        <p>${addressHtml}</p>
        <p class="muted">${escapeHtml(customerPhone)}</p>
      </div>
      <div class="card">
        <h2>Order details</h2>
        <p><strong>Order:</strong> ${escapeHtml(order.order_number)}</p>
        <p><strong>Date:</strong> ${escapeHtml(placedDate)}</p>
        <p><strong>Payment:</strong> ${escapeHtml(paymentLabel)}</p>
        <p><strong>Status:</strong> ${escapeHtml(paymentState)}</p>
      </div>
    </div>
    <table>
      <thead><tr><th class="center" style="width:6%">#</th><th style="width:46%">Item</th><th class="center" style="width:8%">Qty</th><th class="num" style="width:20%">Rate</th><th class="num" style="width:20%">Amount</th></tr></thead>
      <tbody>${items}</tbody>
    </table>
    <div class="totals">
      <div class="row"><span>Subtotal</span><span>${moneyText(order.subtotal)}</span></div>
      <div class="row"><span>Delivery</span><span>${moneyText(order.shipping_fee)}</span></div>
      ${order.discount ? `<div class="row"><span>Discount</span><span>-${moneyText(order.discount)}</span></div>` : ""}
      <div class="total"><span>Total</span><span>${moneyText(order.total)}</span></div>
    </div>
    <div class="notes">
      <div class="note-box">
        <strong>Payment & delivery</strong><br>
        ${escapeHtml(paymentLabel)} · ${escapeHtml(paymentState)}<br>
        ${isCod ? "Please keep exact change ready at delivery." : "Payment received. Thank you."}<br>
        ${itemCount} item${itemCount === 1 ? "" : "s"} in this order.
      </div>
      <div class="note-box">
        <strong>Order note</strong><br>
        ${order.customer_note ? escapeHtml(order.customer_note) : "No customer note."}
      </div>
    </div>
    <div class="signature"><span></span>Authorised signatory</div>
    <div class="footer">
      <div><strong>${BRAND.name}</strong><br>${BRAND.address}<br>${BRAND.phone} · ${BRAND.email}</div>
      <div style="text-align:right">${BRAND.website}<br>Returns accepted within 7 days.<br>Thank you for shopping with us.</div>
    </div>
  </div>
  </body></html>`;

  const label = `<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Label ${escapeHtml(order.order_number)}</title>
  <style>
    @page{size:100mm 150mm;margin:0}
    *{box-sizing:border-box}
    html,body{margin:0;padding:0}
    body{font-family:"Segoe UI",Arial,sans-serif;background:#e9e2e4;color:#23171b;-webkit-print-color-adjust:exact;print-color-adjust:exact}
    .toolbar{position:fixed;top:10px;right:10px;display:flex;gap:6px;z-index:10}
    .toolbar button{border:0;border-radius:999px;padding:8px 12px;font:600 10px "Segoe UI",Arial,sans-serif;background:#55182a;color:#fff;cursor:pointer}
    .toolbar button+button{background:#fff;color:#55182a;border:1px solid #ead4dc}
    .label{width:100mm;height:150mm;margin:8mm auto;padding:5.5mm;background:#fff;box-shadow:0 12px 30px rgba(0,0,0,.18);display:flex;flex-direction:column;gap:2.2mm;overflow:hidden}
    .header{display:flex;align-items:center;justify-content:space-between;gap:3mm;padding-bottom:2.5mm;border-bottom:.35mm solid #ead4dc}
    .brand{display:flex;align-items:center;gap:2.5mm}
    .brand img{width:12mm;height:12mm;object-fit:contain}
    .brand-name{font-family:Georgia,serif;font-size:12pt;font-weight:700;color:#55182a;line-height:1}
    .brand-tag{margin-top:.8mm;font-size:5.2pt;letter-spacing:.16em;text-transform:uppercase;color:#b76e79}
    .ship-badge{border:.3mm solid #55182a;border-radius:1.2mm;padding:1mm 2mm;font-size:5.8pt;font-weight:700;letter-spacing:.1em;text-transform:uppercase;color:#55182a;white-space:nowrap}
    .order{display:flex;align-items:flex-end;justify-content:space-between;gap:3mm}
    .order h1{margin:0;font-size:16pt;line-height:1;color:#55182a;letter-spacing:.01em}
    .order .date{font-size:6.6pt;color:#777;text-align:right}
    .cod{display:flex;align-items:center;justify-content:space-between;gap:3mm;padding:2.4mm 3mm;border:.45mm solid #55182a;border-radius:1.8mm;background:#fdf3f6}
    .cod .cod-label{font-size:6pt;font-weight:700;letter-spacing:.14em;text-transform:uppercase;color:#b76e79}
    .cod .cod-sub{margin-top:.5mm;font-size:5.6pt;color:#777}
    .cod .cod-amount{font-size:17pt;font-weight:800;line-height:1;color:#55182a;white-space:nowrap}
    .cod.prepaid{background:#f3f8f4;border-color:#5b7a62}
    .cod.prepaid .cod-amount{font-size:13pt;color:#3f6b4a}
    .to{flex:0 0 auto;border:.35mm solid #dfc3cc;border-radius:1.8mm;padding:2.8mm;overflow:hidden}
    .to h2{margin:0 0 1.2mm;font-size:6pt;letter-spacing:.14em;text-transform:uppercase;color:#b76e79}
    .to .name{margin:0;font-size:11pt;font-weight:700;color:#55182a;line-height:1.2}
    .to p{margin:.8mm 0 0;font-size:8.3pt;line-height:1.35;word-break:break-word}
    .to .phone{font-size:9.2pt;font-weight:700}
    .to .note{margin-top:2mm;padding-top:1.5mm;border-top:.3mm dashed #ead4dc;font-size:6.8pt;color:#6b5a61;line-height:1.35;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
    .to .note strong{color:#b76e79}
    .packing{flex:1;min-height:0;border:.3mm solid #ead4dc;border-radius:1.8mm;padding:2.2mm;overflow:hidden}
    .packing h2{margin:0 0 .6mm;font-size:5.8pt;letter-spacing:.14em;text-transform:uppercase;color:#b76e79}
    .packing ul{list-style:none;margin:0;padding:0;display:grid;gap:.5mm}
    .packing li{display:flex;justify-content:space-between;gap:2mm;font-size:6.6pt;line-height:1.2;color:#3d2a31}
    .packing li span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
    .packing li strong{white-space:nowrap;color:#55182a}
    .packing p{margin:.6mm 0 0;font-size:5.6pt;color:#777}
    .meta{display:grid;grid-template-columns:1fr 1fr;gap:2mm}
    .meta .box{border:.3mm solid #ead4dc;border-radius:1.4mm;padding:1.8mm 2mm;font-size:7pt;color:#4d3a42}
    .meta .box strong{display:block;margin-bottom:.6mm;font-size:5.4pt;letter-spacing:.1em;text-transform:uppercase;color:#b76e79}
    .footer{margin-top:auto;padding-top:2mm;border-top:.3mm solid #ead4dc;display:flex;justify-content:space-between;gap:3mm;font-size:5.6pt;color:#777;line-height:1.35}
    .footer strong{color:#55182a}
    @media print{body{background:#fff}.toolbar{display:none}.label{margin:0;box-shadow:none}}
  </style></head><body>
  <div class="toolbar"><button type="button" onclick="window.print()">Print label</button><button type="button" onclick="window.close()">Close</button></div>
  <div class="label">
    <div class="header">
      <div class="brand">
        <img src="${logoUrl}" alt="">
        <div>
          <div class="brand-name">${BRAND.name}</div>
          <div class="brand-tag">${BRAND.tagline}</div>
        </div>
      </div>
      <div class="ship-badge">Ship to</div>
    </div>
    <div class="order">
      <h1>${escapeHtml(order.order_number)}</h1>
      <div class="date">${escapeHtml(placedDate)}<br>${escapeHtml(status)}</div>
    </div>
    ${codBox}
    <div class="to">
      <h2>Deliver to</h2>
      <p class="name">${escapeHtml(addressOf(order, "recipient") || customerName)}</p>
      <p class="phone">${escapeHtml(customerPhone)}</p>
      <p>${addressHtml}</p>
      ${order.customer_note ? `<p class="note"><strong>Note:</strong> ${escapeHtml(order.customer_note)}</p>` : ""}
    </div>
    <div class="packing">
      <h2>Packing list</h2>
      <ul>
        ${order.items
          .slice(0, 4)
          .map(
            (item) => `<li><span>${escapeHtml(item.product_name)}</span><strong>×${item.quantity}</strong></li>`,
          )
          .join("")}
      </ul>
      ${order.items.length > 4 ? `<p>+${order.items.length - 4} more item(s)</p>` : ""}
    </div>
    <div class="meta">
      <div class="box"><strong>Items</strong>${itemCount} item${itemCount === 1 ? "" : "s"}</div>
      <div class="box"><strong>Payment</strong>${escapeHtml(paymentLabel)}<br>${escapeHtml(paymentState)}</div>
      <div class="box"><strong>Order value</strong>${moneyWhole(order.total)}</div>
      <div class="box"><strong>Status</strong>${escapeHtml(status)}</div>
    </div>
    <div class="footer">
      <div><strong>${BRAND.name}</strong><br>${BRAND.address}<br>${BRAND.phone}</div>
      <div style="text-align:right">${BRAND.website}<br>${BRAND.email}</div>
    </div>
  </div>
  </body></html>`;

  win.document.open();
  win.document.write(mode === "invoice" ? invoice : label);
  win.document.close();

  const printWhenReady = () => {
    if (win.closed) {
      return;
    }

    const images = Array.from(win.document.images);
    const pending = images.filter((image) => !image.complete);
    const trigger = () => {
      if (!win.closed) {
        win.focus();
        win.print();
      }
    };

    if (pending.length === 0) {
      window.setTimeout(trigger, 120);
      return;
    }

    let remaining = pending.length;
    const done = () => {
      remaining -= 1;

      if (remaining <= 0) {
        window.setTimeout(trigger, 120);
      }
    };

    for (const image of pending) {
      image.addEventListener("load", done, { once: true });
      image.addEventListener("error", done, { once: true });
    }

    // Never leave the print window hanging if an image cannot load.
    window.setTimeout(trigger, 2000);
  };

  window.setTimeout(printWhenReady, 80);
}

export function AdminOrders() {
  const [status, setStatus] = useState<(typeof statuses)[number]>("all");
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");
  const [busyId, setBusyId] = useState("");
  const [actionError, setActionError] = useState("");
  const [detail, setDetail] = useState<AdminOrderDetail | null>(null);
  const [detailLoading, setDetailLoading] = useState(false);
  const [shippingDraft, setShippingDraft] = useState("");
  const [savingShipping, setSavingShipping] = useState(false);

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
      setShippingDraft(String(response.order.shipping_fee / 100));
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

  async function printOrderFromList(
    order: AdminOrder,
    mode: "invoice" | "label",
  ) {
    setActionError("");

    try {
      const response = await authorizedRequest<{ order: AdminOrderDetail }>(
        `/admin/orders/${order.id}`,
      );
      printOrder(response.order, mode);
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not prepare this print out.",
      );
    }
  }

  async function saveShipping() {
    if (!detail) {
      return;
    }

    const amount = Number(shippingDraft);

    if (!Number.isFinite(amount) || amount < 0) {
      setActionError("Enter a valid delivery charge.");
      return;
    }

    setSavingShipping(true);
    setActionError("");

    try {
      const response = await authorizedRequest<{ order: AdminOrderDetail }>(
        `/admin/orders/${detail.id}/shipping`,
        {
          method: "PATCH",
          body: { shipping_fee: Math.round(amount * 100) },
        },
      );
      setDetail(response.order);
      setShippingDraft(String(response.order.shipping_fee / 100));
      await reload();
    } catch (caught) {
      setActionError(
        caught instanceof ApiError
          ? caught.message
          : "Could not update the delivery charge.",
      );
    } finally {
      setSavingShipping(false);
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
                          onClick={() => void printOrderFromList(order, "invoice")}
                          className="inline-flex items-center gap-1 rounded-full border border-forest/15 bg-card px-2 py-1 text-[9px] font-semibold text-forest transition-colors hover:bg-forest/5"
                        >
                          <Printer className="size-2.5" />
                          Invoice
                        </button>
                        <button
                          type="button"
                          onClick={() => void printOrderFromList(order, "label")}
                          className="inline-flex items-center gap-1 rounded-full border border-gold/40 bg-gold/10 px-2 py-1 text-[9px] font-semibold text-forest-deep transition-colors hover:bg-gold/20"
                        >
                          <Printer className="size-2.5" />
                          Label
                        </button>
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
                  <div className="flex items-center justify-between gap-2 rounded-xl bg-sand/40 px-2 py-1.5">
                    <label htmlFor="order-shipping" className="text-[9px] font-bold uppercase tracking-[0.08em] text-muted-foreground">
                      Delivery ₹
                    </label>
                    <div className="flex items-center gap-1.5">
                      <Input
                        id="order-shipping"
                        value={shippingDraft}
                        onChange={(event) => setShippingDraft(event.target.value)}
                        inputMode="decimal"
                        className="h-7 w-20 rounded-lg bg-background px-2 text-right text-[10.5px]"
                      />
                      <Button
                        type="button"
                        size="sm"
                        onClick={() => void saveShipping()}
                        disabled={savingShipping}
                        className="h-7 rounded-full px-2.5 text-[9px]"
                      >
                        {savingShipping ? "..." : "Update"}
                      </Button>
                    </div>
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
