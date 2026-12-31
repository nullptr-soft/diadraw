/** A minimal typed event emitter: what the core reports, fanned out to listeners. */
export class Emitter<Events> {
  readonly #listeners = new Map<keyof Events, Set<(event: never) => void>>();

  /** Calls `listener` for every event of this type. The function returned stops that. */
  on<K extends keyof Events>(type: K, listener: (event: Events[K]) => void): () => void {
    let set = this.#listeners.get(type);
    if (!set) {
      set = new Set();
      this.#listeners.set(type, set);
    }
    set.add(listener);
    return () => {
      set.delete(listener);
    };
  }

  /**
   * Calls the listeners of this event. One added or removed by a listener counts from the next
   * event.
   */
  emit<K extends keyof Events>(type: K, event: Events[K]): void {
    for (const listener of [...(this.#listeners.get(type) ?? [])]) {
      (listener as (event: Events[K]) => void)(event);
    }
  }

  /** Removes every listener. */
  clear(): void {
    this.#listeners.clear();
  }
}
