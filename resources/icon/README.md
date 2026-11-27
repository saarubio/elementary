# App icon

`icon-1024.png` / `icon-512.png` (stable) and `icon-dev-*` (dev build, with a DEV tag) are
drawn by `make-icon.js` (Node + Playwright): run `node make-icon.js` here to redraw them.
CMake passes them to JUCE as ICON_BIG / ICON_SMALL, which builds the macOS .icns.
