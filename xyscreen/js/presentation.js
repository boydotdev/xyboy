// Hold the first incomplete page transition for at most 300 ms. Repeated
// incomplete bursts are motion: a brief COMPLETE must not re-arm the hold on
// every animation cycle. A 300 ms quiet gap re-arms it for the next page change.
export class PresentationGate {
  constructor() { this.since = null; this.lastIncomplete = -Infinity; }
  accept(complete, now, whole = true) {
    if (!whole) { this.since = null; this.lastIncomplete = -Infinity; return true; }
    if (complete) { this.since = null; return true; }
    this.since ??= now - this.lastIncomplete < 300 ? now - 300 : now;
    this.lastIncomplete = now;
    return now - this.since >= 300;
  }
}
