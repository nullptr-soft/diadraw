// The desktop app's recent files, for File › Open recent: the paths of the files opened or saved
// last, newest first, kept in this app's storage so that every window and the next start share
// them.

const KEY = 'diadraw.recent';

/** How many recent files the menu lists. */
export const MAX_RECENT = 10;

/** The recent files' paths, newest first. */
export function recentFiles(): string[] {
  try {
    const saved: unknown = JSON.parse(localStorage.getItem(KEY) ?? '[]');
    return Array.isArray(saved)
      ? saved.filter((p): p is string => typeof p === 'string').slice(0, MAX_RECENT)
      : [];
  } catch {
    return [];
  }
}

/** Remembers the list, up to its limit. */
function write(paths: readonly string[]): void {
  try {
    localStorage.setItem(KEY, JSON.stringify(paths.slice(0, MAX_RECENT)));
  } catch {
    // Storage full or off: the menu is a convenience.
  }
}

/** Puts `path` first. */
export function addRecent(path: string): void {
  write([path, ...recentFiles().filter((p) => p !== path)]);
}

/** Takes `path` off the list (a file that has gone). */
export function removeRecent(path: string): void {
  write(recentFiles().filter((p) => p !== path));
}

/** Empties the list. */
export function clearRecent(): void {
  write([]);
}

/** A recent file as the menu names it: the file's name, then its folder. */
export function recentLabel(path: string): string {
  const parts = path.split(/[\\/]/);
  const name = parts.pop() ?? path;
  const folder = parts.at(-1);
  return folder ? `${name} — ${folder}` : name;
}
