#/bin/bash

# ICO

inkscape -w 16 -h 16 -o siftium_16.png org.siftium.Siftium.svg
inkscape -w 24 -h 24 -o siftium_24.png org.siftium.Siftium.svg
inkscape -w 32 -h 32 -o siftium_32.png org.siftium.Siftium.svg
inkscape -w 48 -h 48 -o siftium_48.png org.siftium.Siftium.svg
inkscape -w 64 -h 64 -o siftium_64.png org.siftium.Siftium.svg
inkscape -w 128 -h 128 -o siftium_128.png org.siftium.Siftium.svg

convert siftium_128.png siftium_64.png siftium_48.png siftium_32.png siftium_24.png siftium_16.png siftium.ico

rm -f siftium_*.png

inkscape -w 1024 -h 1024 -o siftium_1024.png org.siftium.Siftium.svg

mkdir siftium.iconset

sips -z 16 16     siftium_1024.png --out siftium.iconset/icon_16x16.png
sips -z 32 32     siftium_1024.png --out siftium.iconset/icon_16x16@2x.png
sips -z 32 32     siftium_1024.png --out siftium.iconset/icon_32x32.png
sips -z 64 64     siftium_1024.png --out siftium.iconset/icon_32x32@2x.png
sips -z 128 128   siftium_1024.png --out siftium.iconset/icon_128x128.png
sips -z 256 256   siftium_1024.png --out siftium.iconset/icon_128x128@2x.png
sips -z 256 256   siftium_1024.png --out siftium.iconset/icon_256x256.png
sips -z 512 512   siftium_1024.png --out siftium.iconset/icon_256x256@2x.png
sips -z 512 512   siftium_1024.png --out siftium.iconset/icon_512x512.png
cp siftium_1024.png siftium.iconset/icon_512x512@2x.png

iconutil -c icns siftium.iconset

rm -f siftium_*.png
rm -rf siftium.iconset

for dir in ../launcher/resources/*/scalable
do
    cp -v org.siftium.Siftium.svg $dir/launcher.svg
done
