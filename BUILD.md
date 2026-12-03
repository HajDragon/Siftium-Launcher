# Build Instructions

On Windows, use MSYS2 UCRT64 with the packages from `.github/workflows/windows.yml`
(including `qt6-declarative` and `qt6-shadertools`), then:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
