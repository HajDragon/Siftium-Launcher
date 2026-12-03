#!/bin/sh -e

mkdir -p dist

find . -type f \( \
    -name "Siftium*.tar.gz" -o \
    -name "Siftium*.exe" -o \
    -name "Siftium*.zip" -o \
    -name "Siftium*.AppImage*" \
\) -not -path "./dist/*" -exec cp {} dist/ \;

# mk source tarball
mv Siftium-source Siftium-"${VERSION}"
tar czf "dist/Siftium-$VERSION.tar.gz" "Siftium-${VERSION}"

echo "-- artifacts installed in $PWD/dist"

ls -lh dist