# dreamco-c-embedded

Embedded C development, microcontroller firmware, device drivers, and real-time systems for the DreamCo engineering network.

## Working vertical slice

This repository provides a portable C11 safety-state machine with fail-closed interlock handling, output gating, and OpenSSL HMAC-SHA256 envelope verification. It is a host-testable safety core, not a board support package or certified firmware.

## Safety boundary

- Emergency-stop, limit, or operator-presence interlock failure forces the FAULT state.
- FAULT remains latched until an explicit reset to DISARMED with all interlocks clear.
- Outputs are zero unless the state is ARMED and all interlocks remain clear.
- No GPIO, motor, radio, or physical device is actuated by this library.

## Build and test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

HMAC keys must be provisioned through the target platform's secure key store and must never be committed.


## Bounded ring buffer

The C11 library includes a caller-owned, allocation-free byte ring buffer with explicit initialization, state validation, capacity/size queries, full/empty handling, wraparound, and reset. The API is not internally synchronized; callers must provide their own critical section or single-owner discipline when sharing it across interrupts or threads. It performs no hardware I/O.


## Native training strategy baseline

The C runtime now exposes a typed function-table contract for strategy preparation, training steps, holdout evaluation, and checkpoint export. Its first statistical implementation is a higher-order n-gram Markov baseline with additive smoothing, perplexity evaluation, deterministic JSON checkpoint output, and SHA-256 artifact identity.

The contract also validates separate training/private-holdout dataset identities, split-bound loader IDs, approved licenses, and provenance/rights/split receipts. This is an initial native statistical baseline, not a neural model executor. DoRA, AFT, foundation-model training, distillation, RL, and production model inference remain separate, evidence-gated work.
