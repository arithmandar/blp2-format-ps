# Changelog

Each release needs a `## [x.y.z]` section here; `scripts\Package-Release.ps1`
copies it into the package and prints it for the GitHub release notes.

## [0.3.0] - 2026-12-21

- Renamed the project to "BLP2 Format Plug-in for Adobe Photoshop" and the
  release package to `BLP2-Format-Plugin-v<version>-Windows-x64.zip`.
- Added trademark and non-affiliation notices to the README and INSTALL.txt.
- Set the copyright holder in LICENSE.
- No functional changes; package renamed to BLP2-Format-Plugin-v0.3.0-Windows-x64.zip"

## [0.2.0] - 2026-12-21

- Release automation and packaging scripts.

## [0.1.0] - 2026-12-20

- First release: file format plug-in for Adobe Photoshop for opening and saving BLP2.
- Open: BLP2 indexed, DXT1, DXT3, DXT5 and raw BGRA textures (base mipmap).
- Save: flattened 8-bit RGB (optional transparency) as uncompressed BGRA BLP2.
- Improved BLP export compatibility and transfer performance.
