# Packed sprite sheets

[Source art](../dark-fantasy/README.md) and generated TexturePacker sheets
serve different purposes. Edit named sources. Repacking a sheet from an
already reduced palette loses detail.

[The manifest](../asset-manifest.json) tracks browser assets. The
[packer](../../scripts/build-sprite-sheets.mjs) defines groups and settings.
`npm run build:sprites` rebuilds the sheets. A focused command such as
`npm run build:sprites -- class-picker-frames vassal-class` selects groups.
Run `npm run check:assets` to verify registered inputs and packed frames.

The browser is frozen. Native also loads standalone images and the
[regional map atlases](../dark-fantasy/map-generation-prototype/README.md).
Check the [native art list](../../native/assets/browser-art.txt) before
assuming that a sheet is used on a particular screen.
