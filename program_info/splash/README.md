# First-launch splash

`siftium-splash-animated.svg` is the source. Qt's SVG renderer can't draw its
blur filters or `width` animations, so the launcher plays a pre-rendered loop
instead: `launcher/resources/siftium/siftium-splash.webp` (4 s, 25 fps).

To regenerate it after changing the SVG (Windows, Microsoft Edge, Node.js 22+,
Python with Pillow):

```
node capture-splash.mjs siftium-splash-animated.svg frames 1280 720 100 25
python -c "from PIL import Image; import glob; f=[Image.open(p).convert('RGB') for p in sorted(glob.glob('frames/f*.png'))]; f[0].save('../../launcher/resources/siftium/siftium-splash.webp', save_all=True, append_images=f[1:], duration=40, loop=0, quality=80)"
```
