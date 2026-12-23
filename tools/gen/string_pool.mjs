// A generated table's strings as one pool, for the C++ tables that hold offsets into it
// (dd::PoolStr, src/base/include/diadraw/base/string_pool.hpp): a row of offsets holds no
// pointers, so the loader relocates nothing, and each string is written once.
//
// MSVC refuses a string literal over 65,535 bytes, even one joined from adjacent literals, so the
// pool is cut into chunks of kStringPoolChunk bytes, each its own literal. A string never spans
// two chunks: one that does not fit in what is left of a chunk starts the next, and its offset
// counts from the start of the pool as if every earlier chunk were full. An offset has 24 bits and
// a size 8, as dd::PoolStr holds them.

/** dd::kStringPoolChunk. */
export const kStringPoolChunk = 32768;

export class StringPool {
  /** `fail(why)` reports a string the pool cannot hold, and does not return. */
  constructor(fail) {
    this.fail = fail;
    this.chunks = [''];
    this.at = new Map();
  }

  /** The C++ initializer of a dd::PoolStr for `text` (`{offset, size}`), adding it once. */
  str(text) {
    const size = Buffer.byteLength(text);
    if (size > 255) {
      this.fail(`${text}: longer than 255 bytes`);
    }
    if (/[^ -~]/.test(text)) {
      this.fail(`${text}: not printable ASCII`);
    }
    if (!this.at.has(text)) {
      const used = Buffer.byteLength(this.chunks.at(-1));
      if (used + size > kStringPoolChunk || used === kStringPoolChunk) {
        this.chunks.push('');
      }
      const offset =
        (this.chunks.length - 1) * kStringPoolChunk + Buffer.byteLength(this.chunks.at(-1));
      if (offset + size >= 1 << 24) {
        this.fail('the string pool is over 16 MB');
      }
      this.at.set(text, offset);
      this.chunks[this.chunks.length - 1] += text;
    }
    return `{${this.at.get(text)}, ${size}}`;
  }

  /** The bytes of every string, each once. */
  get bytes() {
    return this.chunks.reduce((n, c) => n + Buffer.byteLength(c), 0);
  }

  /**
   * The pool as the C++ array `name` that a dd::PoolStr<name> reads: each chunk as literal lines
   * of about 100 characters, after a comment that says what it is.
   */
  cpp(name) {
    const lines = this.chunks
      .map((c) => (c.match(/.{1,96}/g) ?? ['']).map((l) => `    ${JSON.stringify(l)}`).join('\n'))
      .join(',\n    // A new chunk.\n');
    return `/// Every string of the tables below, each once, without separators, in chunks of
/// dd::kStringPoolChunk bytes at most (see diadraw/base/string_pool.hpp).
static_assert(dd::kStringPoolChunk == ${kStringPoolChunk}, "tools/gen/string_pool.mjs writes chunks of another size");
constexpr const char* ${name}[] = {
${lines},
};`;
  }
}
