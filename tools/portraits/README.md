# Creature portraits

The portrait export tool (`portrait-export.cpp` and its wrapper `export-creature-portraits.ps1`) is a private
asset tool and no longer part of this repository.

## Whole Dungeonbook portraits

The Dungeonbook loads numbered 1024 by 1024 JPEGs directly from materials/portraits/whole/<catalog-id>/. Each skin-visible catalog has 100 images; the two helmeted knight and two face-hidden cultist catalogs have 50. Each has an index.cfg with TAB-separated image number, filename and comma-separated feature tags. Images 51 through 100 have new faces, hairstyles and features, each with a distinct painted skin shade within the color family of images 01 through 50. The first fifty remain unchanged. Images retain their painted colors; only the unchanged creature-bar fallback uses portrait tinting. preview_tints.py remains the reference for that fallback. Whole-image asset checks run without compiling; decoder and save/network unit tests run in the integrator build.
