import type { Session } from "./useSession";

// One colour per slot. The waveform takes the colour of the selected song.
export const SLOT_COLORS = ["#ff7a9c", "#a78bfa", "#60c8ff", "#a3e635"];

type SongSlotsProps = {
  session: Session;
  onSelect: (slot: number) => void;
  onLoad: (slot: number) => void;
};

export function SongSlots({ session, onSelect, onLoad }: SongSlotsProps) {
  // "+ Load" fills the selected slot if it is empty, else the next free one, else replaces.
  const free = session.slots.findIndex((slot) => !slot.name);
  const target = session.slots[session.active].name && free >= 0 ? free : session.active;

  return (
    <div className="slots">
      {session.slots.map((slot, index) => (
        <button
          type="button"
          key={index}
          className={["slot", !slot.name && "slot-empty", slot.missing && "slot-missing"].filter(Boolean).join(" ")}
          style={{ "--song": SLOT_COLORS[index] } as React.CSSProperties}
          aria-pressed={index === session.active}
          title={slot.name}
          onClick={() => {
            onSelect(index);
            if (!slot.name) onLoad(index);
          }}
        >
          {index + 1}&ensp;{slot.loading ? "Loading…" : slot.name || "empty"}
          {slot.missing && " !"}
        </button>
      ))}
      <button type="button" className="load" onClick={() => onLoad(target)}>
        + Load
      </button>
    </div>
  );
}
