# Skybox

- Kloppenheim 06 (Pure Sky), Poly Haven: https://polyhaven.com/a/kloppenheim_06_puresky
- Artists: Greg Zaal (original), Jarod Guest (sky edits).
- License: CC0 1.0, https://creativecommons.org/publicdomain/zero/1.0/ . Commercial use, modification and redistribution are permitted; attribution is optional. Verified against https://polyhaven.com/license on 2026-09-30.
- Official 8K linear HDR source: https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/8k/kloppenheim_06_puresky_8k.hdr
- Source MD5: `4e853a7134635b333c1bde6d1019f452` (verified against the official asset API).
- Distributed file: `Textures/PolyHaven/kloppenheim_06_puresky_8k_cube.dds`.
- Conversion: bilinear equirectangular sampling to six 2048 x 2048 Direct3D cube faces, 12 mip levels, BC6H unsigned HDR compression, preserving linear luminance. File size: 33,554,740 bytes (32 MiB). Used for both background and liquid reflections.
- Converted SHA-256: `D4305D83257D555F5F17A3CAD6A4EC7BDF65DD310C87D5928C9708068A26EA5A`.

`scripts/Import-Skybox.ps1` downloads, verifies and converts the source using `scripts/Convert-Skybox.cpp` and the bundled DirectXTex library. Only the converted DDS and these provenance notes are packaged. Website thumbnails, logos and preview renders are not included.
