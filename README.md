# BLP2 Photoshop

Windows x64 Adobe Photoshop File Format plug-in and BLP2 codec.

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
root containing `pluginsdk`, then restart Visual Studio. For example, with the
SDK installed in the current user's Downloads folder, run in PowerShell:

```powershell
[Environment]::SetEnvironmentVariable('PHOTOSHOP_SDK_ROOT', 'C:\Users\User\Downloads\adobe_photoshop_sdk_2027_win_v1.0', 'User')
```

Alternatively, create a local `PhotoshopSDK.props.user` file in the repository
root (it is ignored by Git), replacing the example path with your SDK root:

```xml
<Project>
  <PropertyGroup>
    <PhotoshopSDKRoot Condition="'$(PhotoshopSDKRoot)'==''">C:\path\to\photoshop-sdk</PhotoshopSDKRoot>
  </PropertyGroup>
</Project>
```

Open or reload `Blp2Photoshop.sln` and build **Release | x64**. You can also
pass `/p:PhotoshopSDKRoot=<SDK root>` to MSBuild. To test the codec
independently, run `build\x64\Release\Blp2CodecTests.exe` (or the Debug executable).

To run the simulated Photoshop host protocol tests from a Visual Studio
Developer PowerShell after setting `PHOTOSHOP_SDK_ROOT`:

```powershell
msbuild tests\Blp2PhotoshopTests\Blp2PhotoshopTests.vcxproj /t:RunProtocolTests /p:Configuration=Release /p:Platform=x64
```

## Try in Photoshop

1. Close Photoshop. Copy `build\x64\Release\Blp2Photoshop.8bi` into the
   `Plug-ins` folder of the Photoshop installation you want to test, for
   example `C:\Program Files\Adobe\Adobe Photoshop 2027\Plug-ins`. This
   may require administrator permission.
2. Start Photoshop, open a supported `.blp` file, and inspect its colors and
   transparency. To test export, use **File > Save a Copy**, select BLP2, save
   a separate file, and reopen it. Use a copy of the original texture; saving
   changes the encoding and drops mipmaps.
3. To uninstall, close Photoshop and remove the copied `Blp2Photoshop.8bi`.

The plug-in uses the Photoshop 2027 SDK's JSON plug-in resource and has not
been verified in a running Photoshop installation. Compatibility with earlier
Photoshop releases is not established.

## BLP2 scope and limitations

- Opens the base mipmap of BLP2 indexed (0/1/4/8-bit alpha), DXT1, DXT3,
  DXT5, and raw BGRA textures. BLP1 and JPEG-backed BLP2 are not supported.
- Saves flattened 8-bit RGB images, with optional transparency, as uncompressed
  BGRA BLP2 without mipmaps. Other color modes and extra channels are rejected;
  layers, metadata, color profiles, and existing mipmaps are not preserved.
- Real Photoshop integration and representative game textures still need
  verification; avoid overwriting originals.

No Photoshop SDK files or Adobe binaries are stored in this repository.

## License

Project code is licensed under the [MIT License](LICENSE). Adobe SDK materials
and Blizzard content are subject to their respective terms.
