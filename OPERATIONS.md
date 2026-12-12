# Operations

## Purpose
Host-testable C11 safety interlock and bounded ring-buffer primitives for embedded-system components.

## Local validation
Run the CMake/CTest suite:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Runtime and safety boundaries
- This repository is a domain specialist, not the central Buddy orchestrator.
- Buddy discovery reads `.dreamco/capability.json`; discovery must not execute repository code.
- No credentials are required for local development or CI. HMAC test keys are synthetic fixtures only.
- CI is validation-only. It must not deploy firmware, publish artifacts, operate hardware, or launch training.
- The library does not actuate GPIO, motors, radios, or physical devices.
- The ring buffer is caller-owned and not internally synchronized. Shared interrupt/thread use requires a separately reviewed critical-section discipline.
- No certified-firmware or target-board safety claim is made.

## Release checklist
1. Exact-head CMake/CTest and repository-intake checks pass.
2. Domain owner reviews safety assumptions and API compatibility.
3. Target-specific hardware validation is separately approved and evidenced before any physical integration.
4. The central Dreamcobots registry is updated to the reviewed immutable commit SHA.

## Buddy capability manifest
`.dreamco/capability.json` records host-testable C11 safety, HMAC verification, and bounded ring-buffer operations. It does not authorize hardware access or autonomous actuation.
