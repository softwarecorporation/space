# Exception ABI probes

- Pass the built `unwind.bin` and a separate output directory to `check-worker.py`. Keep the Clang-generated landing pads and guest export lookup in the test path. Check rethrow behavior on both contexts.
