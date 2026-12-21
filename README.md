# BLP2 Format Plug-in for Adobe Photoshop

A Windows x64 file format plug-in for Adobe Photoshop that opens and saves
BLP2 textures, plus a standalone BLP2 codec library.

## Project approach

The Photoshop-facing component should be a native C++ **File Format plug-in**
built with Adobe's Photoshop SDK. It should register BLP2 for Photoshop's Open
and Save dialogs. This is different from a UXP panel plug-in, which does not
add a custom format handler to those dialogs.

BLP parsing and encoding live in a separate C++ library so they can be tested
without Photoshop or the Adobe SDK. The native format plug-in uses Adobe's
Photoshop SDK to exchange image data with Photoshop.

## Requirements

- Visual Studio 2026 with the **Desktop development with C++** workload, MSVC
  v145 x64 build tools, and a Windows 10 or 11 SDK
- Windows 10/11 x64 and a compatible 64-bit Photoshop installation
- Photoshop 2027 C++ SDK, downloaded and extracted separately from Adobe

## Build and test

Set the user environment variable `PHOTOSHOP_SDK_ROOT` to the extracted SDK
root containing `pluginsdk`, then restart Visual Studio. Keep the SDK outside
the repository (Adobe's license does not allow redistributing it) and in a
location that is not cleaned up automatically, such as `C:\Dev\SDKs`. For
example, run in PowerShell:

```powershell
[Environment]::SetEnvironmentVariable('PHOTOSHOP_SDK_ROOT', 'C:\Dev\SDKs\Photoshop_SDK', 'User')
```

Environment variable changes only apply to programs started afterwards, so
restart Visual Studio and any terminals or runner services.

Alternatively, create a local `PhotoshopSDK.props.user` file in the repository
root (it is ignored by Git), replacing the example path with your SDK root:

```xml
<Project>
  <PropertyGroup>
    <PhotoshopSDKRoot Condition="'$(PhotoshopSDKRoot)'==''">C:\path\to\photoshop-sdk</PhotoshopSDKRoot>
  </PropertyGroup>
</Project>
```

Open or reload `BLP2-Format-PS.sln` and build **Release | x64**. You can also
pass `/p:PhotoshopSDKRoot=<SDK root>` to MSBuild. To test the codec
independently, run `build\x64\Release\Blp2CodecTests.exe` (or the Debug executable).

To run the simulated Photoshop host protocol tests from a Visual Studio
Developer PowerShell after setting `PHOTOSHOP_SDK_ROOT`:

```powershell
msbuild tests\Blp2-format-psTests\Blp2-format-psTests.vcxproj /t:RunProtocolTests /p:Configuration=Release /p:Platform=x64
```

## Releasing

Releases are built and published manually; the Adobe SDK is only needed on the
machine that compiles. To publish a new version:

1. Add a `## [x.y.z] - yyyy-mm-dd` section to `CHANGELOG.md` summarizing the
   changes.
2. Build `BLP2-Format-PS.sln` as **Release | x64**, run the tests (see above),
   and commit everything, including the changelog.
3. Package the build (no SDK or rebuild is needed for this step):

   ```powershell
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Package-Release.ps1 -Version 1.0.1
   ```

   This creates `dist\BLP2-Format-Plugin-v1.0.1-Windows-x64.zip` and a `.sha256`
   file. The ZIP contains `Blp2-format-ps.8bi`, `INSTALL.txt` (from
   `packaging\INSTALL.txt`), `RELEASE-NOTES.txt` (from the changelog), and the
   license. The script prints the release notes to paste into GitHub and warns
   if the plug-in looks older than the sources or the tree is uncommitted.
4. Tag and push: `git tag v1.0.1` then `git push origin v1.0.1`.
5. On GitHub, open **Releases > Draft a new release**, choose that tag, paste
   the notes, attach the ZIP and `.sha256`, tick **Set as a pre-release** for
   versions like `1.1.0-rc.1`, and publish.

Each version needs a new output; the script refuses to overwrite an existing
package. Use and distribute SDK-derived binaries only as Adobe's terms permit.

## Try in Photoshop

1. Close Photoshop. Copy `build\x64\Release\Blp2-format-ps.8bi` into the
   `Plug-ins\File Formats` folder of the Photoshop installation you want to
   test, for example
   `C:\Program Files\Adobe\Adobe Photoshop 2027\Plug-ins\File Formats`.
   Create the `File Formats` folder if it does not exist. This may require
   administrator permission.

   Place the plug-in in `File Formats`, not directly in `Plug-ins`. When it is
   directly in `Plug-ins`, Photoshop 2027 lists BLP2 for saving but does not
   open `.blp` files.
2. Start Photoshop, open a supported `.blp` file, and inspect its colors and
   transparency. To test export, use **File > Save a Copy**, select BLP2, save
   a separate file, and reopen it. Use a copy of the original texture; saving
   changes the encoding and drops mipmaps.
3. To uninstall, close Photoshop and remove `Blp2-format-ps.8bi` from
   `Plug-ins\File Formats`.

Upgrading from 0.1.0 or 0.2.0: the plug-in file was renamed from
`Blp2Photoshop.8bi` to `Blp2-format-ps.8bi`. Delete the old file so Photoshop
does not load two BLP2 plug-ins, and move the new file into
`Plug-ins\File Formats` if you placed it directly in `Plug-ins`.

The plug-in is built with the Photoshop 2027 SDK and has been tested with Adobe
Photoshop 2027 on Windows x64. Earlier Photoshop versions have not been tested
and may not work. The plug-in is provided as is, without warranty (see
[LICENSE](LICENSE)); keep backups of your textures.

## BLP2 scope and limitations

- Opens the base mipmap of BLP2 indexed (0/1/4/8-bit alpha), DXT1, DXT3,
  DXT5, and raw BGRA textures. BLP1 and JPEG-backed BLP2 are not supported.
- Saves flattened 8-bit RGB images, with optional transparency, as uncompressed
  BGRA BLP2 without mipmaps. Other color modes and extra channels are rejected;
  layers, metadata, color profiles, and existing mipmaps are not preserved.
- Not every BLP2 variant found in game data has been tested; save to a new
  file and avoid overwriting originals.

No Photoshop SDK files or Adobe binaries are stored in this repository.

## Game assets

The codec is written from publicly available community documentation of the
BLP2 format. This repository contains no Blizzard game files, and none should be
added: do not commit, attach to issues, or include in pull requests any
texture or other file extracted from World of Warcraft, whether original or
converted. Tests use synthetic images generated in code.

## License

Project code is licensed under the [MIT License](LICENSE). Adobe SDK materials
and Blizzard content are subject to their respective terms.

## Trademarks

Adobe and Photoshop are either registered trademarks or trademarks of Adobe in
the United States and/or other countries. World of Warcraft, Warcraft and
Blizzard Entertainment are trademarks or registered trademarks of Blizzard
Entertainment, Inc. in the U.S. and/or other countries. This project is an
independent work and is not affiliated with, endorsed by, or sponsored by Adobe
or Blizzard Entertainment.
