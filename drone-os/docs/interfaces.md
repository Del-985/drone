# Offline interface specification 0.3.0-dev

Scope: synthetic diagnostic records and offline review only. No executable kernel or operational aircraft interfaces.

## Contracts

Record: severity must be a declared enum value; message borrows readable storage for its declared length. Null is allowed only for empty views. Validation cannot prove pointer lifetime.

Summary: caller-owned counters; invalid records and overflow leave counters unchanged. No concurrent access contract.

ReviewRecord: nonzero identifier and declared review state. Lookup returns first valid matching entry; duplicate identifiers are allowed. No match returns out_of_range; zero identifier returns invalid_argument.

## Error conventions

Check Status or Result::ok before consuming a result value. Error payloads are not meaningful. No exceptions or dynamic allocation in these contracts.

## Dependencies and versioning

Offline interfaces may depend on shared portable headers; shared headers must not depend on either OS. LandOS remains independent. No hardware or transport dependencies. Interface changes must update documentation and tests together. Breaking changes require an explicit version change and migration note before stable release. Development versions do not promise ABI stability.

## Acceptance

Host contract tests cover invalid enum values, empty views, overflow, missing identifiers and duplicate lookup behavior. CI must pass before verification is recorded. Executable kernel interfaces remain outside this offline specification.
