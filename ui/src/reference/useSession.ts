import { useEffect, useState } from "react";
import * as Juce from "@juce-framework/webview";
import { isBrowserPreview } from "../juce/mockJuce";
import { previewCommand, previewSession } from "./preview";

export type Slot = { name: string; loading: boolean; missing: boolean; error: string };

// What the plugin says is going on (see describeSession() in PluginEditor.cpp).
export type Session = {
  slots: Slot[];
  active: number;
  // About the song in the active slot; a length of 0 means there is none ready.
  lengthSeconds: number;
  loopStart: number;
  loopEnd: number;
  peaks: number[]; // 0 to 1
  matched: boolean;
  gainDb: number;
  limited: boolean;
  locked: boolean;
  reference: boolean; // true: you are hearing the reference
  listen: number; // index into LISTEN_MODES
  follow: boolean;
  nudgeMs: number;
  mixSeconds: number; // of the 10 needed before Match works
};

export const LISTEN_MODES = ["Stereo", "Mono", "Mid · centre", "Side · edges"];
export const MIX_SECONDS_NEEDED = 10;

export type Command =
  | ["selectSlot", number]
  | ["setLoop", number, number]
  | ["match"]
  | ["setLocked", boolean]
  | ["setReference", boolean]
  | ["setListen", number]
  | ["setFollow", boolean]
  | ["setNudge", number];

type Backend = {
  addEventListener(eventId: string, callback: (payload: unknown) => void): unknown;
  removeEventListener(token: unknown): void;
};

const native = (name: string) => (isBrowserPreview ? null : Juce.getNativeFunction(name));
const getState = native("getState");
const chooseSong = native("chooseSong");
const command = native("command");

export function useSession() {
  const [session, setSession] = useState<Session | null>(isBrowserPreview ? previewSession : null);

  // The plugin only reports changes, so read the answer back after each command.
  const refresh = () => void getState?.().then((current) => setSession(current as Session));

  useEffect(() => {
    if (isBrowserPreview) return;

    const backend = (window as unknown as { __JUCE__: { backend: Backend } }).__JUCE__.backend;
    const token = backend.addEventListener("session", (payload) => setSession(payload as Session));
    refresh();

    return () => backend.removeEventListener(token);
  }, []);

  return {
    session,
    send: (...args: Command) => {
      if (command) void command(...args).then(refresh);
      else setSession((current) => current && previewCommand(current, args));
    },
    // keepLoop is for finding a moved file again.
    chooseSong: (slot: number, keepLoop = false) => void chooseSong?.(slot, keepLoop),
  };
}
