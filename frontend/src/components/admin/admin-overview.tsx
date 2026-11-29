"use client";

import {
  ArrowRight,
  BadgeCheck,
  Boxes,
  Package,
  ShoppingBag,
  Star,
  Users,
  Wallet,
} from "lucide-react";

import {
  AdminError,
  AdminLoading,
  AdminPanelCard,
  AdminStat,
  AdminTable,
  Money,
  StatusBadge,
  useAdminData,
  type AdminSectionId,
} from "@/components/admin/admin-ui";
import type {
  AdminDashboard,
  AdminOrder,
  PaginatedResponse,
} from "@/lib/api";

export function AdminOverview({
  onNavigate,
}: {
  onNavigate: (section: AdminSectionId) => void;
}) {
  const dashboard = useAdminData<{ dashboard: AdminDashboard }>(
    "/admin/dashboard",
  );
  const recent = useAdminData<PaginatedResponse<"orders", AdminOrder>>(
    "/admin/orders?limit=6",
  );

  const stats = dashboard.data?.dashboard;
  const orders = recent.data?.orders ?? [];

  return (
    <div className="space-y-4">
      {dashboard.error ? (
        <AdminError message={dashboard.error} onRetry={dashboard.reload} />
      ) : null}

      {dashboard.loading && !stats ? (
        <AdminLoading label="Loading dashboard..." />
      ) : stats ? (
        <div className="grid grid-cols-2 gap-3 lg:grid-cols-4">
          <AdminStat
            label="Orders today"
            value={String(stats.orders_today)}
            hint={`${stats.pending_orders} pending · ${stats.confirmed_orders} confirmed`}
            tone="forest"
          />
          <AdminStat
            label="Total revenue"
            value={<Money paisa={stats.total_revenue} />}
            hint={`${stats.total_orders} orders all time`}
            tone="gold"
          />
          <AdminStat
            label="Customers"
            value={String(stats.customers)}
            hint="Active customer accounts"
            tone="sky"
          />
          <AdminStat
            label="Needs attention"
            value={String(stats.pending_reviews + stats.low_stock_variants)}
            hint={`${stats.pending_reviews} reviews · ${stats.low_stock_variants} low stock`}
            tone="clay"
          />
        </div>
      ) : null}

      <div className="grid gap-3 sm:grid-cols-2 lg:grid-cols-4">
        {[
          {
            label: "Pending orders",
            value: stats?.pending_orders ?? 0,
            section: "orders" as const,
            icon: Package,
          },
          {
            label: "Confirmed orders",
            value: stats?.confirmed_orders ?? 0,
            section: "orders" as const,
            icon: ShoppingBag,
          },
          {
            label: "Pending reviews",
            value: stats?.pending_reviews ?? 0,
            section: "reviews" as const,
            icon: Star,
          },
          {
            label: "Low stock variants",
            value: stats?.low_stock_variants ?? 0,
            section: "inventory" as const,
            icon: Boxes,
          },
        ].map((item) => (
          <button
            key={item.label}
            type="button"
            onClick={() => onNavigate(item.section)}
            className="group flex items-center justify-between gap-3 rounded-[1.3rem] border border-border/70 bg-card p-3.5 text-left shadow-xs transition-colors hover:border-forest/30"
          >
            <span className="flex items-center gap-3">
              <span className="flex size-9 items-center justify-center rounded-full bg-forest/8 text-forest">
                <item.icon className="size-4" strokeWidth={1.9} />
              </span>
              <span>
                <span className="block text-[10px] font-bold uppercase tracking-[0.12em] text-muted-foreground">
                  {item.label}
                </span>
                <span className="mt-0.5 block font-display text-xl font-semibold text-forest-deep">
                  {item.value}
                </span>
              </span>
            </span>
            <ArrowRight className="size-3.5 text-forest/30 transition-transform group-hover:translate-x-0.5 group-hover:text-forest" />
          </button>
        ))}
      </div>

      <AdminPanelCard
        title="Recent orders"
        description="The latest orders placed on the storefront."
        action={
          <button
            type="button"
            onClick={() => onNavigate("orders")}
            className="inline-flex h-8 items-center gap-1 rounded-full border border-forest/20 px-3 text-[10px] font-semibold text-forest transition-colors hover:bg-forest/5"
          >
            All orders
            <ArrowRight className="size-3" />
          </button>
        }
      >
        {recent.error ? (
          <AdminError message={recent.error} onRetry={recent.reload} />
        ) : recent.loading && orders.length === 0 ? (
          <AdminLoading label="Loading orders..." />
        ) : orders.length === 0 ? (
          <p className="rounded-xl bg-sand/40 px-4 py-8 text-center text-[11.5px] text-muted-foreground">
            No orders have been placed yet.
          </p>
        ) : (
          <AdminTable
            headings={["Order", "Customer", "Items", "Total", "Status", "Placed"]}
          >
            {orders.map((order) => (
              <tr key={order.id} className="bg-card">
                <td className="whitespace-nowrap px-3 py-2.5 text-[11.5px] font-semibold text-forest-deep">
                  {order.order_number}
                </td>
                <td className="px-3 py-2.5 text-[11px] text-muted-foreground">
                  <span className="block text-forest-deep">
                    {order.customer_name || "Guest"}
                  </span>
                  {order.customer_phone ?? order.customer_email ?? ""}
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
              </tr>
            ))}
          </AdminTable>
        )}
      </AdminPanelCard>

      <div className="grid gap-3 sm:grid-cols-3">
        {[
          {
            title: "Cash on delivery",
            text: "COD is the live payment method. Confirm orders before dispatch.",
            icon: Wallet,
          },
          {
            title: "Verified customers",
            text: "Only delivered orders can submit verified reviews.",
            icon: BadgeCheck,
          },
          {
            title: "Customer accounts",
            text: "Review customer order history and lifetime value.",
            icon: Users,
          },
        ].map((card) => (
          <div
            key={card.title}
            className="rounded-[1.3rem] border border-border/60 bg-sand/25 p-4"
          >
            <card.icon className="size-5 text-forest" strokeWidth={1.7} />
            <p className="mt-2 text-[11.5px] font-semibold text-forest-deep">
              {card.title}
            </p>
            <p className="mt-1 text-[10.5px] leading-5 text-muted-foreground">
              {card.text}
            </p>
          </div>
        ))}
      </div>
    </div>
  );
}
