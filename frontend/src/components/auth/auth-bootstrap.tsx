"use client";

import { useEffect } from "react";

import { bootstrapAuth } from "@/lib/auth-store";

export function AuthBootstrap() {
  useEffect(() => {
    bootstrapAuth();
  }, []);

  return null;
}
