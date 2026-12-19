# SDL3 for Xbox

The app's window, controller and file access go through SDL3 for Xbox apps. This is a changed version of SDL, not the original.

- **SDL** is by Sam Lantinga and the SDL contributors: https://github.com/libsdl-org/SDL (zlib licence)
- **The Xbox (UWP) version** is by XboxEmulationHub, with work by worleydl and SternXD: https://github.com/XboxEmulationHub/SDL3-UWP
- **Our changes** on top are in `xbox/sdl3-uwp.patch` of https://github.com/skitzellez/VisualPinball-Xbox

To build the same file (Visual Studio 2022):

```
git clone https://github.com/XboxEmulationHub/SDL3-UWP sdl3-uwp
cd sdl3-uwp
git checkout ddd5d4f99
git apply ../VisualPinball-Xbox/xbox/sdl3-uwp.patch
cmake -S . -B build-uwp -G "Visual Studio 17 2022" -A x64 -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0 -DSDL_OPENGLES=OFF
cmake --build build-uwp --config RelWithDebInfo
```

`xbox/package.sh` looks for the `sdl3-uwp` folder next to this repository, or where `SDL3_UWP` points.
