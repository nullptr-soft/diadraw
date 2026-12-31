import { describe, expect, it } from 'vitest';
import {
  asksFirst,
  newcomer,
  readFinished,
  readPlace,
  rememberFinished,
  rememberOffer,
  resumable,
  writePlace,
} from './tutorial-record';

const KEY = 'diadraw.onboarding';

/** Storage as a browser gives it, over a map. */
function store(entries: Record<string, string> = {}) {
  const map = new Map(Object.entries(entries));
  return {
    map,
    getItem: (key: string) => map.get(key) ?? null,
    setItem: (key: string, value: string) => void map.set(key, value),
    removeItem: (key: string) => void map.delete(key),
  };
}

const blocked = {
  getItem: () => {
    throw new Error('blocked');
  },
  setItem: () => {
    throw new Error('blocked');
  },
  removeItem: () => {
    throw new Error('blocked');
  },
};

describe('the tutorial place', () => {
  it('is none until one is written, and comes back as written', () => {
    const s = store();
    expect(readPlace(s)).toBeUndefined();
    writePlace({ tutorial: 'tour', step: 2, shown: false }, s);
    expect(readPlace(s)).toEqual({ tutorial: 'tour', step: 2, shown: false });
  });

  it('is forgotten, and takes its entry with it when nothing else is there', () => {
    const s = store();
    writePlace({ tutorial: 'tour', step: 1, shown: true }, s);
    writePlace(undefined, s);
    expect(readPlace(s)).toBeUndefined();
    expect(s.map.has(KEY)).toBe(false);
  });

  it('keeps what else the entry holds', () => {
    const s = store({ [KEY]: '{"offer":"answered"}' });
    writePlace({ tutorial: 'tour', step: 0, shown: true }, s);
    expect(JSON.parse(s.map.get(KEY)!)).toEqual({
      offer: 'answered',
      place: { tutorial: 'tour', step: 0, shown: true },
    });
    writePlace(undefined, s);
    expect(s.map.get(KEY)).toBe('{"offer":"answered"}');
  });

  it.each([
    ['not JSON', '{'],
    ['not an object', '"tour"'],
    ['a list', '[1]'],
    ['null', 'null'],
    ['no place', '{}'],
    ['a place that is no object', '{"place":3}'],
    ['a tutorial that is no name', '{"place":{"tutorial":1,"step":0}}'],
    ['a step that is no number', '{"place":{"tutorial":"tour","step":"1"}}'],
    ['a step before the first', '{"place":{"tutorial":"tour","step":-1}}'],
    ['a step that is no whole number', '{"place":{"tutorial":"tour","step":1.5}}'],
  ])('reads %s as no place', (_, entry) => {
    expect(readPlace(store({ [KEY]: entry }))).toBeUndefined();
  });

  it('shows the bar unless the entry says it was closed', () => {
    const entry = '{"place":{"tutorial":"tour","step":1}}';
    expect(readPlace(store({ [KEY]: entry }))).toEqual({ tutorial: 'tour', step: 1, shown: true });
  });

  it('works without storage', () => {
    expect(readPlace(undefined)).toBeUndefined();
    expect(readPlace(blocked)).toBeUndefined();
    expect(() => writePlace({ tutorial: 'tour', step: 0, shown: true }, blocked)).not.toThrow();
    expect(() => writePlace(undefined, undefined)).not.toThrow();
  });
});

describe('newcomer', () => {
  /** A first visit to the web app, at its own Welcome diagram. */
  const first = { main: true, returning: false, opened: false, shared: false };

  it('says what a first visit has open', () => {
    expect(newcomer(first)).toBe('welcome');
    expect(newcomer({ ...first, shared: true })).toBe('link');
    expect(newcomer({ ...first, opened: true })).toBe('file');
    // The desktop app opened with a file shows that file, whatever the address holds.
    expect(newcomer({ ...first, opened: true, shared: true })).toBe('file');
  });

  it.each([
    ['at the working copy', {}],
    ['by a share link, which wins over the working copy', { shared: true }],
    ['with a file, which wins over the working copy', { opened: true }],
  ])('is no one who has been here before and arrives %s', (_, how) => {
    expect(newcomer({ ...first, returning: true, ...how })).toBeUndefined();
  });

  it.each([
    ['a new diagram', {}],
    ['a file', { opened: true }],
  ])('is no one in a further window of the desktop app on %s', (_, how) => {
    expect(newcomer({ ...first, main: false, ...how })).toBeUndefined();
  });
});

describe('asksFirst', () => {
  it('asks nothing of a diagram that loses nothing', () => {
    // The Welcome diagram, an example, a saved file: each can be opened again as it is.
    expect(asksFirst({ dirty: false, linked: false })).toBeUndefined();
  });

  it('asks about a diagram that only its share link holds', () => {
    expect(asksFirst({ dirty: false, linked: true })).toBe('link');
  });

  it('asks about unsaved changes first: the link does not hold them', () => {
    expect(asksFirst({ dirty: true, linked: false })).toBe('changes');
    expect(asksFirst({ dirty: true, linked: true })).toBe('changes');
  });
});

describe('the offer of the tour', () => {
  it('is made once: the first ask remembers it, and every later one says no', () => {
    const s = store();
    expect(rememberOffer(s)).toBe(true);
    expect(JSON.parse(s.map.get(KEY)!)).toEqual({ offered: true });
    expect(rememberOffer(s)).toBe(false);
    expect(rememberOffer(s)).toBe(false);
  });

  it('keeps the place of a tutorial, and outlives it', () => {
    const s = store();
    writePlace({ tutorial: 'tour', step: 2, shown: true }, s);
    expect(rememberOffer(s)).toBe(true);
    expect(readPlace(s)).toEqual({ tutorial: 'tour', step: 2, shown: true });
    writePlace(undefined, s);
    expect(s.map.get(KEY)).toBe('{"offered":true}');
    expect(rememberOffer(s)).toBe(false);
  });

  it('is made over an entry that cannot be read', () => {
    const s = store({ [KEY]: '{' });
    expect(rememberOffer(s)).toBe(true);
    expect(s.map.get(KEY)).toBe('{"offered":true}');
  });

  it('is not made where it cannot be remembered', () => {
    expect(rememberOffer(blocked)).toBe(false);
    // Storage that reads and does not write: it is full, or the browser keeps nothing.
    const full = {
      ...store(),
      setItem: () => {
        throw new Error('full');
      },
    };
    expect(rememberOffer(full)).toBe(false);
  });
});

describe('resumable', () => {
  const tour = { id: 'tour', document: 'model {\n}\n' };
  const other = { id: 'other', document: 'model {\n  a = process\n}\n' };
  const place = { tutorial: 'tour', step: 1, shown: true };

  it('finds the tutorial whose practice diagram the visit restored', () => {
    expect(resumable(place, [other, tour], { saved: tour.document })).toBe(tour);
    // The working copy may have been edited since: it is what it was opened as that counts.
    expect(
      resumable({ ...place, tutorial: 'other' }, [other, tour], { saved: other.document }),
    ).toBe(other);
  });

  it('finds none without a place, a tutorial of that id or a restored working copy', () => {
    expect(resumable(undefined, [tour], { saved: tour.document })).toBeUndefined();
    expect(
      resumable({ ...place, tutorial: 'gone' }, [tour], { saved: tour.document }),
    ).toBeUndefined();
    expect(
      resumable({ ...place, tutorial: 'toString' }, [tour], { saved: tour.document }),
    ).toBeUndefined();
    expect(resumable(place, [tour], undefined)).toBeUndefined();
    expect(resumable(place, [], { saved: tour.document })).toBeUndefined();
  });

  it('finds none in a diagram of the person’s own', () => {
    // Opened as something else: another document, or the practice diagram of another tutorial.
    expect(
      resumable(place, [tour, other], { saved: 'model {\n  mine = process\n}\n' }),
    ).toBeUndefined();
    expect(resumable(place, [tour, other], { saved: other.document })).toBeUndefined();
    // Saved somewhere since: the practice diagram became a file of theirs.
    expect(resumable(place, [tour], { saved: tour.document, handle: {} })).toBeUndefined();
  });
});

describe('the tutorials taken to their end', () => {
  it('are none before any is, and each is kept once, in the order they were finished', () => {
    const s = store();
    expect(readFinished(s)).toEqual([]);
    rememberFinished('views', s);
    rememberFinished('tour', s);
    rememberFinished('views', s);
    expect(readFinished(s)).toEqual(['views', 'tour']);
    expect(s.map.get(KEY)).toBe('{"finished":["views","tour"]}');
  });

  it('are kept beside the place and the offer, which keep them', () => {
    const s = store();
    expect(rememberOffer(s)).toBe(true);
    writePlace({ tutorial: 'tour', step: 4, shown: true }, s);
    rememberFinished('tour', s);
    expect(readPlace(s)).toEqual({ tutorial: 'tour', step: 4, shown: true });
    expect(rememberOffer(s)).toBe(false);
    // The tutorial ends, another starts: the list stays.
    writePlace(undefined, s);
    writePlace({ tutorial: 'views', step: 0, shown: true }, s);
    expect(readFinished(s)).toEqual(['tour']);
    expect(JSON.parse(s.map.get(KEY)!)).toEqual({
      offered: true,
      finished: ['tour'],
      place: { tutorial: 'views', step: 0, shown: true },
    });
  });

  it.each([
    ['no list', '{"finished":"tour"}', []],
    ['a list of other things', '{"finished":[1,null,{"id":"tour"},"views"]}', ['views']],
    ['an entry that is not an object', '["tour"]', []],
    ['an entry that cannot be read', '{', []],
  ])('reads %s as what it can', (_, entry, expected) => {
    expect(readFinished(store({ [KEY]: entry }))).toEqual(expected);
  });

  it('writes a list over one that cannot be read, and keeps the rest of the entry', () => {
    const s = store({ [KEY]: '{"offered":true,"finished":7,"later":"kept"}' });
    rememberFinished('tour', s);
    expect(JSON.parse(s.map.get(KEY)!)).toEqual({
      offered: true,
      later: 'kept',
      finished: ['tour'],
    });
  });

  it('are not remembered where storage is blocked or full, without an error', () => {
    expect(readFinished(blocked)).toEqual([]);
    expect(() => rememberFinished('tour', blocked)).not.toThrow();
    const full = {
      ...store(),
      setItem: () => {
        throw new Error('full');
      },
    };
    expect(() => rememberFinished('tour', full)).not.toThrow();
    expect(readFinished(full)).toEqual([]);
  });
});
