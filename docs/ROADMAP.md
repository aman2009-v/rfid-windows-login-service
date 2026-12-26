# Roadmap

The recovered bridge is a research and historical reference, not a complete authentication system.

## Phase 1: reproducibility

- Record build dependencies and establish an isolated build environment.
- Replace live events with synthetic test inputs in tests.
- Verify normal shutdown, transport errors and stale event handling using a mock hub.

## Phase 2: security review

- Document trust boundaries and failure modes.
- Ensure identifiers and secrets are not logged or committed.
- Research supported authentication mechanisms and explicit user consent.

## Phase 3: future integration

- Keep event processing isolated from sign-in functionality.
- Only pursue integration using supported Windows authentication mechanisms after review.

No milestones above are claimed complete.
