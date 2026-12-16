# Device entry points

- `mouse.in` handles kernel PS/2 input. `input.in` also builds as an SCI component. Check both decoders when changing scan codes or initialization. Preserve seat ownership when publishing events.
- Use `scripts/check-ps2-mouse-init.py`, `scripts/check-input-sci.py` and `scripts/check-desktop-launcher.py` for the affected paths. `time.in` also has a separate image check in `scripts/check-time-component.sh`.
