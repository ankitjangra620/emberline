import { haptic } from "./haptics";
import { isBrowserPreview } from "./juce/mockJuce";
import { SLOT_COLORS, SongSlots } from "./reference/SongSlots";
import { LISTEN_MODES, MIX_SECONDS_NEEDED, useSession, type Session } from "./reference/useSession";
import { Waveform } from "./reference/Waveform";

function formatTime(seconds: number) {
  const whole = Math.floor(seconds);
  return `${Math.floor(whole / 60)}:${String(whole % 60).padStart(2, "0")}`;
}

function describeMatch({ lengthSeconds, matched, gainDb, limited, mixSeconds }: Session) {
  if (!lengthSeconds) return "Load a song to start";
  if (matched && limited) return `Turned up ${gainDb.toFixed(1)} dB (limited to avoid distortion)`;
  if (matched) return `Reference turned ${gainDb > 0 ? "up" : "down"} ${Math.abs(gainDb).toFixed(1)} dB`;
  if (mixSeconds < MIX_SECONDS_NEEDED) return `Play your mix… ${Math.floor(mixSeconds)} of ${MIX_SECONDS_NEEDED} s heard`;
  return "Press Match";
}

export default function App() {
  const { session, send, chooseSong } = useSession();

  // For the moment before the plugin has answered.
  if (!session) return <main className="plugin" />;

  const slot = session.slots[session.active];
  const ready = session.lengthSeconds > 0;
  const { reference, locked, follow, listen, nudgeMs } = session;
  const hearingReference = reference && ready;

  const switchTo = (toReference: boolean) => {
    if (toReference !== reference) haptic("generic");
    send("setReference", toReference);
  };

  return (
    <main className="plugin" style={{ "--song": SLOT_COLORS[session.active] } as React.CSSProperties}>
      <header className="header">
        <h1>Emberline</h1>
        {isBrowserPreview && <span className="badge">Browser preview · no audio</span>}
        {(reference || listen !== 0) && (
          <p className="warning" role="status">
            You are not hearing your plain mix. Check before a real-time export.
          </p>
        )}
      </header>

      <section>
        <h2>1 · Pick a reference song</h2>
        <SongSlots session={session} onSelect={(index) => send("selectSlot", index)} onLoad={(index) => chooseSong(index)} />
      </section>

      <section>
        <h2>{follow ? "2 · The song follows your project" : "2 · Drag across the song to choose the part to compare"}</h2>
        <Waveform
          session={session}
          onLoad={() => chooseSong(session.active)}
          onFind={() => chooseSong(session.active, true)}
          onLoop={(start, end) => send("setLoop", start, end)}
        />
        <div className="times">
          <span className={slot.error ? "error" : ""} role="status">
            {slot.error || slot.name}
          </span>
          <span>{ready && !follow && `${formatTime(session.loopStart)} – ${formatTime(session.loopEnd)}`}</span>
        </div>
      </section>

      <section>
        <h2>3 · Make both equally loud</h2>
        <div className="match-row">
          <button
            type="button"
            className="match"
            disabled={!ready || locked || session.mixSeconds < MIX_SECONDS_NEEDED}
            onClick={() => send("match")}
          >
            Match
          </button>
          <button type="button" className="option lock" aria-pressed={locked} onClick={() => send("setLocked", !locked)}>
            {locked ? "Locked" : "Lock"}
          </button>
          <span className="match-text" role="status">
            {describeMatch(session)}
          </span>
        </div>
      </section>

      <section>
        <h2>4 · Switch and listen</h2>
        <div className="ab">
          <button type="button" className="ab-button ab-mix" aria-pressed={!reference} onClick={() => switchTo(false)}>
            MY MIX
            <span>{!reference ? "● Playing now" : "Click to hear your song"}</span>
          </button>
          <button
            type="button"
            className="ab-button ab-reference"
            aria-pressed={reference}
            disabled={!ready && !reference}
            onClick={() => switchTo(true)}
          >
            REFERENCE
            <span>{!ready ? "No song ready" : hearingReference ? `● Playing ${slot.name}` : `Click to hear ${slot.name}`}</span>
          </button>
        </div>
      </section>

      <footer className="footer">
        <div className="choice" role="group" aria-label="Listen">
          <span className="choice-label">Listen</span>
          {LISTEN_MODES.map((mode, index) => (
            <button type="button" key={mode} className="option" aria-pressed={index === listen} onClick={() => send("setListen", index)}>
              {mode}
            </button>
          ))}
        </div>
        <div className="choice" role="group" aria-label="Play">
          <span className="choice-label">Play</span>
          <button type="button" className="option" aria-pressed={!follow} onClick={() => send("setFollow", false)}>
            Free loop
          </button>
          <button type="button" className="option" aria-pressed={follow} onClick={() => send("setFollow", true)}>
            Follow my song
          </button>
          <span className="nudge">Nudge {nudgeMs > 0 ? `+${nudgeMs}` : nudgeMs} ms</span>
          {[-1, 1].map((direction) => (
            <button
              type="button"
              key={direction}
              className="option"
              disabled={!follow}
              aria-label={direction < 0 ? "Nudge earlier" : "Nudge later"}
              title="10 ms. Hold Shift for 1 ms."
              onClick={(event) => send("setNudge", nudgeMs + direction * (event.shiftKey ? 1 : 10))}
            >
              {direction < 0 ? "−" : "+"}
            </button>
          ))}
        </div>
      </footer>
    </main>
  );
}
