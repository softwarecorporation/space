# Nanokernel mechanisms

- Keep capability checks at each syscall boundary. Do not expose the capability table in startup data. Treat raw entry calls in `native-call.in` separately from ordinary `.in` calls with language error propagation.
- Check `scripts/check-architecture-boundaries.sh` and `scripts/check-kernel-contracts.sh`. For mapping changes, exercise the actual CPL3 path, including a denied access. A CPL0 identity-map clone cannot demonstrate user isolation.
