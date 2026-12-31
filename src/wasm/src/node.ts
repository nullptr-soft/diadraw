/**
 * Node's file system as the core reads it (`DiaDraw.setFileSystem`), for hosts running in Node,
 * such as the VS Code extension.
 */
import { readdirSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import type { HostFileSystem } from './index.js';

/**
 * The file system of the computer, for `DiaDraw.setFileSystem`: how the core reads the libraries
 * and files that a document imports. What can't be read is undefined.
 */
export function nodeFileSystem(env: NodeJS.ProcessEnv = process.env): HostFileSystem {
  return {
    read: (path) => {
      try {
        return readFileSync(path);
      } catch {
        return undefined;
      }
    },
    list: (dir) => {
      try {
        return readdirSync(dir);
      } catch {
        return undefined;
      }
    },
    join: (dir, name) => join(dir, name),
    parent: (path) => dirname(path),
    env: (name) => env[name],
  };
}
