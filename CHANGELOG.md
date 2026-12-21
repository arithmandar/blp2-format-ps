# Changelog

Each release needs a `## [x.y.z]` section here; `scripts\Package-Release.ps1`
copies it into the package and prints it for the GitHub release notes.

## [1.0.1] - 2026-12-21

Documentation fix. The plug-in code is unchanged apart from the version number.

- Fixed the installation instructions: install `Blp2-format-ps.8bi` in the
  `Plug-ins\File Formats` subfolder (create it if needed), for example
  `C:\Program Files\Adobe\Adobe Photoshop 2027\Plug-ins\File Formats`.
  When the plug-in is directly in `Plug-ins`, Photoshop lists BLP2 for saving
  but cannot open `.blp` files.
- If you installed 1.0.0 directly in `Plug-ins`, move the file into
  `Plug-ins\File Formats`.
- Added this case to Troubleshooting in INSTALL.txt.

## [1.0.0] - 2026-12-21

First stable release. Tested with Adobe Photoshop 2027 on Windows x64. No
changes to how BLP2 files are opened or saved.

- Renamed the project to "BLP2 Format Plug-in for Adobe Photoshop".
- Renamed the plug-in file from `Blp2Photoshop.8bi` to `Blp2-format-ps.8bi`.
  If you installed 0.1.0 or 0.2.0, delete the old `Blp2Photoshop.8bi` from
  your Plug-ins folder.
- Renamed the release package to `BLP2-Format-Plugin-v1.0.0-Windows-x64.zip`.
- Added version information to the plug-in file (Properties > Details).
- Added trademark and non-affiliation notices to the README and INSTALL.txt.
- Set the copyright holder in LICENSE.

## [0.2.0] - 2026-12-21

- Release automation and packaging scripts.

## [0.1.0] - 2026-12-20

- First release: file format plug-in for Adobe Photoshop for opening and saving BLP2.
- Open: BLP2 indexed, DXT1, DXT3, DXT5 and raw BGRA textures (base mipmap).
- Save: flattened 8-bit RGB (optional transparency) as uncompressed BGRA BLP2.
- Improved BLP export compatibility and transfer performance.
