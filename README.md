# Catmull-Rom ribbon with raylib 5.5

Extract the ZIP. In PowerShell, open the extracted directory and run:

    .\spline.exe points.txt track.png 0.6

The arguments are a text file with one x,y pair per line, a PNG or JPEG texture, and the positive full ribbon width in coordinate units. The 64-bit Windows executable includes raylib. It draws into a hidden graphics context, exports output.png in the current directory, and exits.

## Build from source

Install MinGW-w64 g++ and extract the raylib 5.5 Windows x64 MinGW SDK from https://github.com/raysan5/raylib/releases/tag/5.5. Set the SDK variable to the folder containing include and lib, then build:

    $sdk = 'C:/libraries/raylib-5.5_win64_mingw-w64'
    g++ -std=c++17 -O2 -static spline.cpp "-I$sdk/include" "-L$sdk/lib" -o spline.exe -lraylib -lopengl32 -lgdi32 -lwinmm

## Presentation walkthrough

1. **Interpolate the path.** The five input points define four uniform Catmull-Rom segments. In extrude(), each cubic uses its neighbors to compute endpoint tangents and is sampled over 64 intervals.
2. **Give the line width.** Rotate the unit tangent by 90 degrees. Add and subtract half the requested width along this perpendicular to obtain the left and right edges. At width 0.6, each edge is 0.3 units from its center sample.
3. **Connect each pair of cross-sections.** drawRibbon() submits four corners per interval using raylib's rlgl module. Each quad becomes two triangles, giving 512 triangles for the sample. The left panel shows a coarser wireframe to make the construction visible.
4. **Wrap the texture.** The two edges use v=0 and v=1. Both share u=distance/repeatLength. Distance accumulates along the sampled curve and repeatLength is the ribbon width times the image aspect ratio. The supplied 192 by 96 texture repeats every 1.2 units. SetTextureWrap enables repetition, and raylib interpolates the UVs across each triangle.
5. **Capture the result.** BeginTextureMode directs both panels into a supersampled render texture. The program reads the pixels back, flips them upright, downsamples, and writes a 1280 by 800 PNG with ExportImage.
