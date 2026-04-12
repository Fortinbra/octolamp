---
name: "firmware-gitignore-hygiene"
description: "How this repo scopes ignore rules for local tooling and Pico firmware build outputs"
domain: "build-hygiene"
confidence: "high"
source: "earned"
---

## Context

Use this when updating repository ignore rules around the Pico SDK workspace in `firmware\`. The goal is to keep local build churn out of Git status without hiding source files, docs, or project configuration that should remain reviewable and commit-ready.

## Patterns

### Scope ignores to generated state

Ignore local machine state like `.copilot\` and specific per-user VS Code files, not whole source directories. This keeps local tooling boring without blocking deliberate shared config later.

### Keep firmware build outputs obvious

Ignore `firmware\build\` and common CMake/Ninja byproducts and produced firmware binaries under `firmware\`. Put these rules in the root `.gitignore` so generated artifacts have one obvious home.

### Do not mask trackable firmware content

Do not ignore `firmware\` broadly. Source, `README.md`, CMake entry points, config templates, and other checked-in project files must stay visible to Git.

## Examples

- `.gitignore`
- `firmware\README.md`
- `firmware\build\CMakeCache.txt`

## Anti-Patterns

- Ignoring all of `.vscode\` when only a few per-user files are local.
- Ignoring all of `firmware\` instead of only generated outputs.
- Adding broad patterns that could hide committed board or build configuration.
