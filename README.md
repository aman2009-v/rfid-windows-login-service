# RFID Windows Login Service

This repository documents a recovered legacy C++ Hub Bridge for an existing local RFID integration. It is an experimental integration artifact, not a standalone Windows sign-in product or a production authentication system. The current checkout contains this documentation only; it does not include reviewed bridge source.

## What this project does not provide

The bridge is not a Windows **Credential Provider** and does not add an option to the Windows sign-in screen. It also does not include the card-enrollment component needed to associate a card with an authorized account, or a supported identity and credential lifecycle. Those are separate, missing components—not capabilities to infer from the bridge.

Do not treat the bridge as a Windows service, installer, account manager, or complete login flow. This repository does not provide those components or instructions for enabling automatic sign-in.

## Security limitations

A card UID is an identifier, not a secret or proof of identity. A UID-only authentication design can be vulnerable to copied, emulated, observed, or replayed identifiers; it does not establish that the presenter is the enrolled person or prove possession of a cryptographic credential. A UID can also be exposed wherever the card is read or logged.

Consequently, a UID by itself must not authorize Windows access or be treated as a password-equivalent credential. Do not use this experimental bridge to protect real accounts, devices, or data.

## Safe simulation

Any evaluation should be limited to a deliberately isolated, disposable test environment:

- Use a disposable virtual machine with no production accounts, sensitive data, or connection to production systems.
- Use synthetic card identifiers and a mock integration. Do not enroll real users or cards, collect real credentials, or connect to a production identity system.
- Do not alter Windows sign-in settings, install the bridge as a service, or attempt unattended or automatic sign-in.
- Keep any test data local and disposable, and discard the environment after evaluation.

These are containment recommendations, not a claim that a simulator or test suite is included in this repository.

## Roadmap toward supported authentication

The bridge should remain isolated from real sign-in while any future work is assessed. A responsible path would require, at minimum:

1. Define the threat model, supported Windows versions, enrollment and recovery processes, and operational ownership.
2. Select a supported Windows authentication architecture, such as a properly reviewed Credential Provider integrated with an established identity system; do not make a raw UID the authenticator.
3. Require a cryptographic, replay-resistant authentication factor and appropriate user verification, with secure enrollment, revocation, recovery, auditing, and failure handling.
4. Obtain security and platform review, and validate the design in isolated environments before considering any controlled deployment.

This is a roadmap, not a report of completed implementation, testing, approval, or adoption. Until those prerequisites are met, treat the bridge as a historical experiment only.
