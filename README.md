# RFID Windows Login Service — legacy Hub Bridge

**Status: experimental legacy integration; incomplete as a standalone project.**

This repository preserves the Windows-side C++ bridge from an earlier ESP32 RFID integration. It was developed to move serial-port ownership from an older Windows backend to the ESP32 Hub, allowing the hub and other desktop tools to share RFID events. It is related to [ESP32 Hub Nexus](https://github.com/aman2009-v/esp32-hub-nexus) and [RFID Studio](https://github.com/aman2009-v/rfid-studio).

## What is included

- Recovered C++ Windows service bridge source.
- Documentation of the project's architecture, limitations and proposed security-oriented roadmap.
- MIT license and contribution guidelines.

The original archive contained only the replacement backend and historical build notes. The existing Credential Provider, enrollment utility, card registrations, stored credentials, Windows service binaries, and installer are not included or reconstructed. Consequently, this repository is not a complete or installable Windows sign-in product.

## Architecture overview

```text
Owned RFID test tag
     |
ESP32 + MFRC522 reader
     |
ESP32 Hub (owns the serial transport)
     |
Legacy Windows bridge (this repository)
     |
Existing external Windows sign-in integration (not included)
```

The bridge was intended to consume local hub events, apply a configured authorization decision, and inform a separate existing Windows integration. That external integration was specific to the original experimental environment.

## Technical scope

- C++17 or later, Windows SDK and Winsock.
- Source is located in `src/RFIDAuthBackend_Hub.cpp`.
- This is a historical backend source snapshot, not a complete Visual Studio solution.
- The original integration and its dependencies must not be assumed present on a new machine.
- The published source is not a production security component. No current build, installation, or sign-in verification has been performed.

## Security limitations

RFID identifiers can be copied or emulated and are not adequate proof of identity. The historical design depends on local messages, a separate credential component and prior configuration; these assumptions are insufficient for secure production authentication. Never use this prototype as a substitute for Windows Hello, a supported security key, or other supported operating-system authentication. Do not install it on a daily-use or managed machine.

The public copy excludes real card identifiers, private credentials, card lists, binaries and operational installation instructions. The original archive remains unchanged.

## Development plan

1. Establish a reproducible source-only build and isolated mock environment.
2. Separate event handling from actual Windows authentication.
3. Add unit tests for event parsing and transport failure without using real credentials.
4. Document the threat model, trust boundaries, privacy and failure modes.
5. Evaluate supported Windows authentication approaches before any production integration.

See [SECURITY.md](SECURITY.md), [CONTRIBUTING.md](CONTRIBUTING.md), and [docs/ROADMAP.md](docs/ROADMAP.md).

## License

MIT applies to the original bridge source and documentation; external dependencies retain their own terms.
