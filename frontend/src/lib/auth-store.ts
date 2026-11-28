"use client";

import { useSyncExternalStore } from "react";

import {
  apiRequest,
  ApiError,
  type ApiUser,
  type AuthResponse,
  type RegisterInput,
} from "@/lib/api";

export type AuthStatus = "loading" | "guest" | "authenticated";

type AuthState = {
  status: AuthStatus;
  user: ApiUser | null;
  accessToken: string | null;
};

const LOADING_STATE: AuthState = {
  status: "loading",
  user: null,
  accessToken: null,
};

const GUEST_STATE: AuthState = {
  status: "guest",
  user: null,
  accessToken: null,
};

let state: AuthState = LOADING_STATE;
let bootstrapStarted = false;
let inFlight: Promise<void> | null = null;

const listeners = new Set<() => void>();

function emit() {
  for (const listener of listeners) {
    listener();
  }
}

function setState(next: AuthState) {
  state = next;
  emit();
}

function subscribe(listener: () => void) {
  listeners.add(listener);
  return () => listeners.delete(listener);
}

function getSnapshot() {
  return state;
}

function getServerSnapshot() {
  return LOADING_STATE;
}

function hasSessionHint() {
  return document.cookie
    .split(";")
    .map((part) => part.trim())
    .some((part) => part.startsWith("cc_session="));
}

function setSessionHint() {
  document.cookie = "cc_session=1; Path=/; Max-Age=2592000; SameSite=Lax";
}

function clearSessionHint() {
  document.cookie = "cc_session=; Path=/; Max-Age=0; SameSite=Lax";
}

async function refreshSession(): Promise<void> {
  if (!hasSessionHint()) {
    setState(GUEST_STATE);
    return;
  }

  if (inFlight) {
    return inFlight;
  }

  inFlight = (async () => {
    try {
      const response = await apiRequest<AuthResponse>("/auth/refresh", {
        method: "POST",
      });
      setState({
        status: "authenticated",
        user: response.user,
        accessToken: response.access_token,
      });
    } catch {
      setState(GUEST_STATE);
    } finally {
      inFlight = null;
    }
  })();

  return inFlight;
}

export function bootstrapAuth(): void {
  if (bootstrapStarted) {
    return;
  }

  bootstrapStarted = true;
  void refreshSession();
}

export function useAuth() {
  return useSyncExternalStore(subscribe, getSnapshot, getServerSnapshot);
}

export function getAccessToken(): string | null {
  return state.accessToken;
}

/**
 * Authenticated request with one transparent refresh-and-retry when the
 * short-lived access token has expired. The account UI mounts only after
 * sign-in, so a missing token is treated as a signed-out session.
 */
export async function authorizedRequest<T>(
  path: string,
  options: Omit<Parameters<typeof apiRequest>[1], "token"> = {},
): Promise<T> {
  async function attempt(): Promise<T> {
    const token = state.accessToken;

    if (!token) {
      throw new Error("Not signed in");
    }

    return apiRequest<T>(path, { ...options, token });
  }

  try {
    return await attempt();
  } catch (error) {
    if (error instanceof ApiError && error.status === 401) {
      await refreshSession();

      if (state.accessToken) {
        return apiRequest<T>(path, { ...options, token: state.accessToken });
      }
    }

    throw error;
  }
}

export async function login(identifier: string, password: string) {
  const response = await apiRequest<AuthResponse>("/auth/login", {
    method: "POST",
    body: { identifier, password },
  });

  setSessionHint();
  setState({
    status: "authenticated",
    user: response.user,
    accessToken: response.access_token,
  });

  return response.user;
}

export async function register(input: RegisterInput) {
  const response = await apiRequest<AuthResponse>("/auth/register", {
    method: "POST",
    body: input,
  });

  setSessionHint();
  setState({
    status: "authenticated",
    user: response.user,
    accessToken: response.access_token,
  });

  return response.user;
}

export async function logout() {
  try {
    await apiRequest("/auth/logout", {
      method: "POST",
      token: state.accessToken,
    });
  } finally {
    clearSessionHint();
    setState(GUEST_STATE);
  }
}

export async function updateUser(user: ApiUser) {
  if (state.status !== "authenticated") {
    return;
  }

  setState({ ...state, user });
}
