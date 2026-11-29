"use client";

import {
  ArrowLeft,
  Boxes,
  LayoutDashboard,
  LogOut,
  Package,
  ShieldAlert,
  ShieldCheck,
  ShoppingBag,
  Star,
  Tags,
  Ticket,
  Users,
  FileText,
} from "lucide-react";
import { useState } from "react";

import { AdminCategories } from "@/components/admin/admin-categories";
import { AdminCoupons } from "@/components/admin/admin-coupons";
import { AdminContentManager } from "@/components/admin/admin-content";
import { AdminCustomers } from "@/components/admin/admin-customers";
import { AdminInventory } from "@/components/admin/admin-inventory";
import { AdminOrders } from "@/components/admin/admin-orders";
import { AdminOverview } from "@/components/admin/admin-overview";
import { AdminProducts } from "@/components/admin/admin-products";
import { AdminReviews } from "@/components/admin/admin-reviews";
import type { AdminSectionId } from "@/components/admin/admin-ui";
import { LoginForm } from "@/components/auth/login-form";
import { Link } from "@/i18n/navigation";
import { logout, useAuth } from "@/lib/auth-store";
import type { ApiUser } from "@/lib/api";
import { container } from "@/lib/styles";
import { cn } from "@/lib/utils";

const staffRoles: ApiUser["role"][] = [
  "support",
  "catalog_manager",
  "admin",
  "super_admin",
];

const sections: Array<{
  id: AdminSectionId;
  label: string;
  icon: typeof LayoutDashboard;
}> = [
  { id: "overview", label: "Overview", icon: LayoutDashboard },
  { id: "orders", label: "Orders", icon: Package },
  { id: "products", label: "Products", icon: ShoppingBag },
  { id: "categories", label: "Categories", icon: Tags },
  { id: "inventory", label: "Inventory", icon: Boxes },
  { id: "customers", label: "Customers", icon: Users },
  { id: "reviews", label: "Reviews", icon: Star },
  { id: "coupons", label: "Coupons", icon: Ticket },
  { id: "content", label: "Content", icon: FileText },
];

const roleLabels: Record<string, string> = {
  support: "Support",
  catalog_manager: "Catalog manager",
  admin: "Administrator",
  super_admin: "Super administrator",
};

function isStaff(user: ApiUser | null) {
  return Boolean(user && staffRoles.includes(user.role));
}

export function AdminPanel() {
  const { status, user } = useAuth();

  if (status === "loading") {
    return (
      <div className={cn(container, "flex min-h-[55vh] items-center justify-center")}>
        <span className="flex items-center gap-2 text-[12px] font-medium text-muted-foreground">
          <span className="size-4 animate-spin rounded-full border-2 border-forest/20 border-t-forest" />
          Checking admin access...
        </span>
      </div>
    );
  }

  if (status === "guest") {
    return (
      <div className={cn(container, "py-10 sm:py-16")}>
        <div className="mx-auto max-w-md">
          <div className="rounded-[2rem] border border-border/70 bg-card p-6 shadow-sm sm:p-8">
            <span className="flex size-11 items-center justify-center rounded-full bg-forest text-cream">
              <ShieldCheck className="size-5" strokeWidth={1.8} />
            </span>
            <p className="mt-4 text-[10px] font-bold uppercase tracking-[0.22em] text-clay">
              Pink Aura Wellness admin
            </p>
            <h1 className="mt-2 font-display text-3xl font-semibold text-forest-deep">
              Staff sign in
            </h1>
            <p className="mt-2 text-[12.5px] leading-6 text-muted-foreground">
              Use an account with admin, support or catalog-manager access.
              Customer accounts cannot open this panel.
            </p>
            <div className="mt-6">
              <LoginForm redirectTo="/admin" />
            </div>
          </div>

          <Link
            href="/"
            className="mt-4 flex items-center justify-center gap-1.5 text-[11px] font-semibold text-forest/60 transition-colors hover:text-forest"
          >
            <ArrowLeft className="size-3.5" />
            Back to the store
          </Link>
        </div>
      </div>
    );
  }

  if (!user || !isStaff(user)) {
    return (
      <div className={cn(container, "py-14 sm:py-20")}>
        <div className="mx-auto max-w-md rounded-[2rem] border border-clay/20 bg-card p-6 text-center shadow-sm sm:p-8">
          <span className="mx-auto flex size-12 items-center justify-center rounded-full bg-clay/10 text-clay">
            <ShieldAlert className="size-5" />
          </span>
          <h1 className="mt-4 font-display text-2xl font-semibold text-forest-deep">
            No admin access
          </h1>
          <p className="mt-2 text-[12px] leading-6 text-muted-foreground">
            You are signed in as{" "}
            <span className="font-semibold text-forest-deep">
              {user?.full_name ?? "a customer"}
            </span>{" "}
            ({user?.role ?? "customer"}). Only staff accounts can open the admin
            panel.
          </p>
          <div className="mt-5 flex flex-col gap-2">
            <button
              type="button"
              onClick={() => void logout()}
              className="inline-flex h-10 items-center justify-center gap-1.5 rounded-full bg-forest px-5 text-[11.5px] font-semibold text-cream transition-colors hover:bg-forest-deep"
            >
              Switch account
            </button>
            <Link
              href="/account"
              className="inline-flex h-10 items-center justify-center rounded-full border border-forest/20 px-5 text-[11.5px] font-semibold text-forest transition-colors hover:bg-forest/5"
            >
              Back to my account
            </Link>
          </div>
        </div>
      </div>
    );
  }

  return <AdminWorkspace user={user} />;
}

function AdminWorkspace({ user }: { user: ApiUser }) {
  const [section, setSection] = useState<AdminSectionId>("overview");
  const [loggingOut, setLoggingOut] = useState(false);

  async function handleLogout() {
    setLoggingOut(true);

    try {
      await logout();
    } finally {
      setLoggingOut(false);
    }
  }

  return (
    <div className={cn(container, "py-8 sm:py-10")}>
      <div className="flex flex-wrap items-end justify-between gap-3">
        <div>
          <p className="flex items-center gap-2 text-[9px] font-bold uppercase tracking-[0.2em] text-clay">
            <span className="h-px w-5 bg-clay/60" />
            Pink Aura Wellness admin
          </p>
          <h1 className="mt-1.5 font-display text-[1.9rem] font-semibold leading-tight tracking-[-0.01em] text-forest-deep sm:text-[2.25rem]">
            Store control room
          </h1>
          <p className="mt-1 text-[11.5px] text-muted-foreground">
            {user.full_name} · {user.email ?? user.phone} ·{" "}
            {roleLabels[user.role] ?? user.role}
          </p>
        </div>
        <div className="flex flex-wrap gap-1.5">
          <Link
            href="/"
            className="inline-flex h-9 items-center gap-1.5 rounded-full border border-forest/20 px-3.5 text-[10.5px] font-semibold text-forest transition-colors hover:bg-forest/5"
          >
            View store
          </Link>
          <button
            type="button"
            onClick={handleLogout}
            disabled={loggingOut}
            className="inline-flex h-9 items-center gap-1.5 rounded-full border border-border/70 bg-card px-3.5 text-[10.5px] font-semibold text-muted-foreground transition-colors hover:border-clay/30 hover:text-clay disabled:opacity-60"
          >
            <LogOut className="size-3.5" />
            {loggingOut ? "Signing out..." : "Sign out"}
          </button>
        </div>
      </div>

      <nav
        aria-label="Admin sections"
        className="mt-5 grid grid-cols-2 gap-1 rounded-[1.2rem] border border-border/70 bg-card p-1.5 shadow-xs min-[480px]:grid-cols-3 lg:flex lg:flex-wrap"
      >
        {sections.map((item) => (
          <button
            key={item.id}
            type="button"
            onClick={() => setSection(item.id)}
            aria-current={section === item.id ? "page" : undefined}
            className={cn(
              "flex min-w-0 items-center justify-center gap-1.5 rounded-xl px-2.5 py-2 text-[11px] font-semibold transition-colors",
              section === item.id
                ? "bg-forest text-cream"
                : "text-forest/65 hover:bg-forest/5 hover:text-forest",
            )}
          >
            <item.icon className="size-3.5 shrink-0" strokeWidth={1.9} />
            <span className="truncate">{item.label}</span>
          </button>
        ))}
      </nav>

      <div className="mt-4">
        {section === "overview" ? (
          <AdminOverview onNavigate={setSection} />
        ) : section === "orders" ? (
          <AdminOrders />
        ) : section === "products" ? (
          <AdminProducts />
        ) : section === "categories" ? (
          <AdminCategories />
        ) : section === "inventory" ? (
          <AdminInventory />
        ) : section === "customers" ? (
          <AdminCustomers />
        ) : section === "reviews" ? (
          <AdminReviews />
        ) : section === "coupons" ? (
          <AdminCoupons />
        ) : (
          <AdminContentManager />
        )}
      </div>
    </div>
  );
}
