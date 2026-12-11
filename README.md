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
