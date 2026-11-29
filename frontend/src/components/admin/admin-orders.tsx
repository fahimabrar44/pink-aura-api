"use client";

import { Loader2 } from "lucide-react";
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
import { ApiError, type AdminOrder, type PaginatedResponse } from "@/lib/api";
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

export function AdminOrders() {
  const [status, setStatus] = useState<(typeof statuses)[number]>("all");
  const [search, setSearch] = useState("");
  const [query, setQuery] = useState("");
  const [busyId, setBusyId] = useState("");
  const [actionError, setActionError] = useState("");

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

      {actionError ? <AdminError message={actionError} /> : null}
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
                    ) : actions.length === 0 ? (
                      <span className="text-[10px] text-muted-foreground">—</span>
                    ) : (
                      <div className="flex flex-wrap gap-1">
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
    </div>
  );
}
