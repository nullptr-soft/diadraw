#!/usr/bin/env node
// Tags a release on the public repository (nullptr-soft/diadraw): pushes vX.Y.Z, X.Y.Z being the
// VERSION on the public branch, at that branch's newest commit. The tag starts the Release
// workflow there (.github/workflows/release.yml), which builds every app and opens a draft
// release. See docs/releasing.md.
//
// It refuses when the tag is already there, when the public branch's VERSION differs from this
// checkout's (the sync pull request with the version bump is not merged yet), or when the GTK
// app's AppStream metadata lists no release for the version (the bump did not go through
// `npm run version:bump`). Nothing changes in this checkout: no local tag is made.
//
// Usage (from anywhere in the private checkout):
//   npm run release:tag [-- --dry-run] [-- --branch main] [-- --public URL]
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

const DEFAULT_PUBLIC_URL = 'https://github.com/nullptr-soft/diadraw.git';
const METAINFO = 'src/apps/gtk/data/com.diadraw.DiaDraw.metainfo.xml';

const USAGE = `Usage: node tools/release-tag.mjs [options]

Pushes the tag vX.Y.Z to the public repository at its branch's newest commit, X.Y.Z being that
commit's VERSION. The tag starts the Release workflow there.

Options:
  --branch NAME   the public branch to release (default: main)
  --public URL    public repository (default: the "public" remote if there is one,
                  otherwise ${DEFAULT_PUBLIC_URL})
  -n, --dry-run   check everything and print the tag, but push nothing
  -h, --help      show this help`;

const repoRoot = fileURLToPath(new URL('..', import.meta.url));

class ReleaseError extends Error {}

/** Runs git in the checkout and returns its trimmed stdout, or null on failure when `allowFail`. */
function git(args, { allowFail = false } = {}) {
  const result = spawnSync('git', args, { cwd: repoRoot, encoding: 'utf8' });
  if (result.error) {
    throw new ReleaseError(`could not run git: ${result.error.message}`);
  }
  if (result.status !== 0) {
    if (allowFail) {
      return null;
    }
    throw new ReleaseError(`git ${args[0]} failed\n${result.stderr.trim()}`);
  }
  return result.stdout.trim();
}

/** The checks before tagging, on the files' contents; returns the problems found. */
export function releaseProblems({ publicVersion, localVersion, metainfo, tagExists }) {
  const problems = [];
  if (!/^\d+\.\d+\.\d+$/.test(publicVersion)) {
    problems.push(`the public VERSION holds "${publicVersion}", not MAJOR.MINOR.PATCH`);
  }
  if (localVersion !== publicVersion) {
    problems.push(
      `the public branch is at version ${publicVersion} but this checkout at ${localVersion}: ` +
        'merge the sync pull request that brings the version bump first',
    );
  }
  if (!metainfo.includes(`<release version="${publicVersion}"`)) {
    problems.push(`${METAINFO} lists no release ${publicVersion}; bump with npm run version:bump`);
  }
  if (tagExists) {
    problems.push(`the public repository already has the tag v${publicVersion}`);
  }
  return problems;
}

function main(argv) {
  const { values } = parseArgs({
    args: argv,
    options: {
      branch: { type: 'string', default: 'main' },
      public: { type: 'string' },
      'dry-run': { type: 'boolean', short: 'n', default: false },
      help: { type: 'boolean', short: 'h', default: false },
    },
  });
  if (values.help) {
    console.log(USAGE);
    return;
  }
  const url =
    values.public ??
    git(['remote', 'get-url', 'public'], { allowFail: true }) ??
    DEFAULT_PUBLIC_URL;

  git(['fetch', '--quiet', '--no-tags', url, `refs/heads/${values.branch}`]);
  const commit = git(['rev-parse', 'FETCH_HEAD^{commit}']);
  const publicVersion = git(['show', `${commit}:VERSION`]);
  const tag = `v${publicVersion}`;
  const problems = releaseProblems({
    publicVersion,
    localVersion: git(['show', 'HEAD:VERSION']),
    metainfo: git(['show', `${commit}:${METAINFO}`]),
    tagExists: git(['ls-remote', '--tags', url, `refs/tags/${tag}`]) !== '',
  });
  if (problems.length) {
    throw new ReleaseError(problems.join('\n'));
  }

  const subject = git(['log', '-1', '--format=%s', commit]);
  console.log(`${tag} at ${commit.slice(0, 10)} "${subject}" on ${url} ${values.branch}`);
  if (values['dry-run']) {
    console.log('Dry run: nothing pushed.');
    return;
  }
  git(['push', url, `${commit}:refs/tags/${tag}`]);
  console.log(`Pushed ${tag}. The Release workflow now builds the apps and drafts the release.`);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  try {
    main(process.argv.slice(2));
  } catch (error) {
    if (!(error instanceof ReleaseError) && !(error instanceof TypeError)) {
      throw error;
    }
    console.error(`release-tag: ${error.message}`);
    process.exit(1);
  }
}
