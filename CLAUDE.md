# CLAUDE.md — hevc.js

> Instruction document for AI agents (Claude Code, etc.) working on this repo.
> Loaded automatically by Claude Code at the start of each session.

## Project context

This is a public pnpm monorepo (https://github.com/lid-labs/hevc.js) shipping
npm packages under the `@hevcjs` scope:

- `packages/core/` → `@hevcjs/core` — HEVC WASM decoder + MSE intercept +
  HEVC → H.264 transcode pipeline (single- and two-track fMP4 muxing)
- `packages/dashjs-plugin/` → `@hevcjs/dashjs-plugin` — dash.js plugin
- `packages/shaka-plugin/` → `@hevcjs/shaka-plugin` — Shaka Player plugin
  (registers a `Transmuxer` for `hev1`/`hvc1`)
- `packages/hlsjs-plugin/` → `@hevcjs/hlsjs-plugin` — hls.js plugin
- `packages/mediabunny-plugin/` → `@hevcjs/mediabunny-plugin` — Mediabunny
  plugin (registers a custom video decoder; no transcoding)

Each plugin consumes `@hevcjs/core` to play HEVC streams in browsers without
native HEVC support. The HEVC decoder lives in `src/` (C++ compiled to WASM
via Emscripten); the JS packages are TypeScript bundled with tsup.

Every commit, PR, tag, release, and npm publish is publicly visible. Treat
each git action accordingly.

## mdma

- **Workflow**: `default` (see `~/.claude/rules/mdma/workflow-default.md`)
- **Git**: `default` (see `~/.claude/rules/mdma/git-default.md`)

## Release workflow — Changesets

This repo uses [Changesets](https://github.com/changesets/changesets) to
manage versioning and publishing.

### When you change code in `packages/*/src/`

1. Before finalizing the PR, run `pnpm changeset` and pick the bump type
   (`patch` / `minor` / `major`) for each affected package.
2. Write a short, clear summary of the change — it ends up in the
   per-package CHANGELOG.md.
3. Commit the generated `.changeset/<random-name>.md` with the PR.
4. PRs touching only docs / CI / tests / build config don't need a changeset.
5. The `Changeset present` CI check fails a PR that changes `src/`,
   `packages/*/src/` or `packages/core/wasm/` without a changeset. A
   change with no observable effect takes `pnpm changeset --empty`.

### Never

- **Never** bump `version` manually in any `package.json` — Changesets
  rewrites it at release time.
- **Never** edit per-package `CHANGELOG.md` by hand — Changesets generates
  the entries from the changeset files.
- **Never** run `pnpm publish` locally for a real publish — the GitHub
  Action `release.yml` is the only authority. Local `pnpm publish --dry-run`
  is fine for verification.

### Release cycle

1. Feature/fix PR includes a changeset → reviewed → merged into `main`.
2. The Changesets GitHub Action opens (or updates) a "Release PR" that
   consolidates pending changesets.
3. When you want to ship: merge the Release PR. If it bumps a package to a
   new major, first go through the open issues labelled `next-major`: they
   hold changes deferred until a breaking release (e.g. #444).
4. The Action then bumps versions, generates CHANGELOGs, publishes to npm,
   and creates GitHub releases + tags automatically.

## Commands

| Command | What it does |
|---|---|
| `pnpm install` | Install workspace dependencies |
| `pnpm build` | Full build (WASM + JS) — needs Emscripten or Docker |
| `pnpm build:js` | JS-only build (fast) |
| `pnpm build:demo` | Bundle for `demo/` (served on GitHub Pages) |
| `pnpm test` | C++ unit tests (ctest) — fastest signal on decoder logic |
| `pnpm test:unit` | JS unit tests (vitest) |
| `pnpm test:e2e` | E2E Playwright tests against the branch (builds WASM + demo first) |
| `pnpm test:e2e:fast` | Same suite, no rebuild |
| `pnpm test:e2e:prod` | Same suite against the published site |

## Testing discipline

- Any new pure JS/TS utility added to `packages/*/src/` SHOULD ship with
  tests in a colocated `*.test.ts` file. Vitest setup lives in
  `packages/core/`.
- Run `pnpm -r typecheck` before pushing, not just a source-only build:
  CI runs `tsc --noEmit` over sources **and** `*.test.ts` files, and
  `vitest run` does not typecheck. The TS target is ES2020 (no
  `Array.prototype.at`, etc.).
- C++ decoder changes MUST keep `pnpm test` green (146+ unit tests +
  pixel-perfect oracle suite). Do not skip oracle tests.
- E2E runs in CI against the PR preview (`preview.yml`, non-blocking for
  now). Run it locally too before merging any change touching
  `mse-intercept.ts`, `segment-transcoder.ts`, `fmp4-muxer.ts`,
  `fmp4-demuxer.ts`, or the `dashjs-plugin` / `shaka-plugin` /
  `hlsjs-plugin` / `mediabunny-plugin` glue code.
- The e2e target is `E2E_BASE_URL`, defaulting to the local demo. Point it
  at a deployed URL to test that instead — `pnpm test:e2e:prod` for the
  published site. Only the local target exercises the cross-origin test.

## Security

- `pnpm audit --prod` MUST return 0 CVEs. The CI fails on prod-level
  vulnerabilities. Dev-only CVEs are acceptable temporarily and tracked in
  the local `BACKLOG.md` (gitignored).
- All GitHub Actions are pinned by SHA (supply chain protection).
- Never commit secrets. Repo-level secrets live in GitHub Settings.

## Documentation conventions

- All public-facing docs (README, CHANGELOG, CONTRIBUTING, this file,
  release notes) are written in **English** so non-French maintainers
  watching the repo can read them.
- Inline code comments and commit messages are also in English.
- Exception: `scripts/dev-port.mjs` is vendored verbatim from the `/mdma-dev-config` skill,
  which installs the same file in every repo. Its comments are in French and stay that way —
  translating the copy here would make it diverge from its source, which is the one thing the
  mechanism exists to prevent. A change belongs upstream, in `lid-labs/mdma`.
