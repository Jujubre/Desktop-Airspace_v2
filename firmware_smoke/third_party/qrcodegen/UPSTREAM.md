# QR Code generator

Project Nayuki, MIT license (notice preserved in both source files).

Source: https://github.com/nayuki/QR-Code-generator/tree/9a217d443937f60cc56c1458c39a211d7f2d3af5/c

The upstream C implementation is stored as `.inc` and included once by the renderer, so native rendering tests and firmware use the same encoder without a separate build dependency. No algorithm changes.
