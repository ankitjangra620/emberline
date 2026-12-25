import type { Command, Session } from "./useSession";

// Stands in for the plugin in a browser tab, so the window can be worked on there.
// No audio: the songs, their shapes and the loudness figure are made up.
const EMPTY_SLOT = { name: "", loading: false, missing: false, error: "" };

export const previewSession: Session = {
  slots: [{ ...EMPTY_SLOT, name: "Demo song A" }, { ...EMPTY_SLOT, name: "Demo song B" }, EMPTY_SLOT, EMPTY_SLOT],
  active: 0,
  lengthSeconds: 214,
  loopStart: 60,
  loopEnd: 120,
  peaks: Array.from({ length: 140 }, (_, i) => 0.15 + 0.85 * Math.abs(Math.sin(i * 0.13) * 0.7 + Math.sin(i * 0.71) * 0.3)),
  matched: false,
  gainDb: -6.2,
  limited: false,
  locked: false,
  reference: false,
  listen: 0,
  follow: false,
  nudgeMs: 0,
  mixSeconds: 10,
};

export function previewCommand(session: Session, command: Command): Session {
  switch (command[0]) {
    case "selectSlot": {
      const loaded = session.slots[command[1]].name !== "";
      return { ...session, active: command[1], lengthSeconds: loaded ? 214 : 0 };
    }
    case "setLoop":
      return { ...session, loopStart: command[1], loopEnd: command[2] };
    case "match":
      return { ...session, matched: true };
    case "setLocked":
      return { ...session, locked: command[1] };
    case "setReference":
      return { ...session, reference: command[1] };
    case "setListen":
      return { ...session, listen: command[1] };
    case "setFollow":
      return { ...session, follow: command[1] };
    case "setNudge":
      return { ...session, nudgeMs: command[1] };
  }
}
