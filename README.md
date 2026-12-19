# BLP2 Photoshop

Windows x64 Adobe Photoshop File Format plug-in and BLP2 codec.

## Project approach

The Photoshop-facing component should be a native C++ **File Format plug-in**
built with Adobe's Photoshop SDK. It should register BLP2 for Photoshop's Open
and Save dialogs. This is different from a UXP panel plug-in, which does not
add a custom format handler to those dialogs.

BLP parsing and encoding live in a separate C++ library so they can be tested
without Photoshop or the Adobe SDK. The repository currently starts with a
strict BLP2 header parser and a Visual Studio solution for the codec and its
tests. Pixel decoding/encoding and the Photoshop SDK adapter are subsequent
milestones.

## Requirements

- Visual Studio 2022 with the **Desktop development with C++** workload
- Windows 10/11 x64
- Adobe Photoshop C++ SDK (downloaded separately from Adobe; not included here)

Open `Blp2Photoshop.sln` in Visual Studio and build `Blp2CodecTests` to run the
codec tests. The Photoshop SDK project will be added when its exact headers and
sample project structure are available locally.

## BLP2 scope

The format layer will target BLP2 (used by World of Warcraft), not BLP1
(Warcraft III). Initial implementation scope is to support opening DXT1/3/5,
paletted, raw BGRA, and JPEG-backed BLP2 files, followed by corresponding
export support. Mipmap handling, alpha behavior, and malformed-file checks
will be covered by codec tests before integration with Photoshop.

## Current status

- [x] Parse and validate the BLP2 fixed header and mipmap data ranges.
- [ ] Decode BLP2 pixel data.
- [ ] Encode BLP2 pixel data.
- [ ] Add the Adobe Photoshop File Format plug-in adapter.
- [ ] Verify in a real Photoshop installation and with representative WoW
      textures.

No Photoshop SDK files or Adobe binaries are stored in this repository.

## License

Project code is licensed under the [MIT License](LICENSE). Adobe SDK materials
and Blizzard content are subject to their respective terms.
