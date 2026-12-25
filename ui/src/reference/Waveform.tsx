import { useRef, useState, type KeyboardEvent, type PointerEvent } from "react";
import type { Session } from "./useSession";

const MIN_LOOP_SECONDS = 0.5; // the same as ReferencePlayer in C++
// A pointer that moved less than this part of the width was a click, not a drag.
const DRAG_THRESHOLD = 0.01;

type WaveformProps = {
  session: Session;
  onLoad: () => void;
  onFind: () => void;
  onLoop: (start: number, end: number) => void;
};

// The song's shape. Drag across it to choose the loop; click to move the loop.
// With the keyboard: arrows move the loop, Shift and arrows change its length.
export function Waveform({ session, onLoad, onFind, onLoop }: WaveformProps) {
  const { peaks, lengthSeconds: length, loopStart, loopEnd, follow } = session;
  const slot = session.slots[session.active];
  const anchor = useRef<number | null>(null);
  const [draft, setDraft] = useState<[number, number] | null>(null);

  if (slot.missing) {
    return (
      <div className="wave wave-empty wave-missing">
        {slot.name} could not be opened.
        <button type="button" className="find" onClick={onFind}>
          Find file…
        </button>
      </div>
    );
  }

  if (!length) {
    return (
      <button type="button" className="wave wave-empty" onClick={onLoad} disabled={slot.loading}>
        {slot.loading ? "Loading…" : "Load a song"}
        <span>WAV, AIFF or FLAC</span>
      </button>
    );
  }

  const fraction = (event: PointerEvent<HTMLButtonElement>) => {
    const box = event.currentTarget.getBoundingClientRect();
    return Math.min(1, Math.max(0, (event.clientX - box.left) / box.width));
  };

  // Keeps a loop of this length inside the song.
  const place = (start: number, loopLength: number) => {
    const size = Math.min(length, Math.max(MIN_LOOP_SECONDS, loopLength));
    const from = Math.min(length - size, Math.max(0, start));
    onLoop(from, from + size);
  };

  const release = () => {
    anchor.current = null;
    setDraft(null);
  };

  const onPointerDown = (event: PointerEvent<HTMLButtonElement>) => {
    event.currentTarget.setPointerCapture(event.pointerId);
    anchor.current = fraction(event);
  };

  const onPointerMove = (event: PointerEvent<HTMLButtonElement>) => {
    if (anchor.current === null) return;
    const now = fraction(event);
    setDraft(Math.abs(now - anchor.current) < DRAG_THRESHOLD ? null : [Math.min(anchor.current, now), Math.max(anchor.current, now)]);
  };

  const onPointerUp = (event: PointerEvent<HTMLButtonElement>) => {
    if (anchor.current === null) return;
    if (draft) place(draft[0] * length, (draft[1] - draft[0]) * length);
    else place(fraction(event) * length - (loopEnd - loopStart) / 2, loopEnd - loopStart);
    release();
  };

  const onKeyDown = (event: KeyboardEvent) => {
    const direction = event.key === "ArrowRight" ? 1 : event.key === "ArrowLeft" ? -1 : 0;
    if (!direction) return;
    event.preventDefault();
    if (event.shiftKey) place(loopStart, loopEnd - loopStart + direction);
    else place(loopStart + direction, loopEnd - loopStart);
  };

  const [from, to] = draft ?? [loopStart / length, loopEnd / length];

  return (
    <button
      type="button"
      className="wave"
      // Following the project plays the whole song, so there is no loop to choose.
      disabled={follow}
      aria-label="Loop. Drag to choose it, arrow keys to move it, Shift and arrows to resize."
      onPointerDown={onPointerDown}
      onPointerMove={onPointerMove}
      onPointerUp={onPointerUp}
      onPointerCancel={release}
      onKeyDown={onKeyDown}
    >
      {peaks.map((peak, index) => {
        const position = (index + 0.5) / peaks.length;
        return (
          <span
            key={index}
            className="wave-bar"
            style={{ height: 3 + peak * 79, opacity: follow || (position >= from && position <= to) ? 1 : 0.35 }}
          />
        );
      })}
      {!follow && (
        <span className="wave-loop" style={{ left: `${from * 100}%`, width: `${(to - from) * 100}%` }}>
          <span>LOOP</span>
        </span>
      )}
    </button>
  );
}
