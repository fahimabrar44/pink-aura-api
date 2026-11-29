import type { ReactNode } from "react";

export default function AdminLayout({ children }: { children: ReactNode }) {
  return (
    <main id="main-content" className="min-h-dvh flex-1 bg-background">
      {children}
    </main>
  );
}
