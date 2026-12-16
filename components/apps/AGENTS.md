# Standalone SCI programs

- Match the app entry and declared capabilities to [build-images.sh](../../scripts/build-images.sh) and the loader's boot kind. Keep application policy out of the shell. A window inside the graphical desktop belongs in `../desktop/`.
- Run `bash scripts/check-image-variants.sh` from the root. Exercise `runapp` with the same input on both images and check output and exit status.
