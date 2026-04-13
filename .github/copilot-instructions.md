# GitHub Copilot Instructions for Octolamp

## Project focus

- Primary implementation work belongs in `firmware\`.
- The firmware target is the Pimoroni Plasma 2350W using the RP2350A and Raspberry Pi RM2 wireless module.
- The LED output path is WS2812 RGB.

## Code design expectations

- Keep the code organized, easy to follow, self-documenting, and simple to extend.
- Prefer small focused modules with clear names and explicit responsibilities.
- Avoid clever abstractions unless they remove repeated hardware-specific detail without hiding behavior.
- Keep board and runtime defaults centralized instead of scattering them across files.

## Configuration rules

- The number of LEDs must be configurable.
- The default LED count is 160.
- Do not hardcode board-specific or LED-count values in multiple places.

## Squad workflow

Before non-trivial work:

1. Read `.squad/team.md` for roles and ownership.
2. Read `.squad/routing.md` for routing expectations.
3. Read `.squad/decisions.md` for shared technical decisions.

If you make a team-relevant decision, write it to `.squad/decisions/inbox/copilot-{brief-slug}.md`.

## Repo boundaries

- Prefer firmware changes inside `firmware\` unless the task clearly requires documentation or workflow updates elsewhere.
- Do not modify models, images, or unrelated docs unless the task calls for it.
- Preserve repo conventions and keep hardware assumptions obvious in both naming and structure.
