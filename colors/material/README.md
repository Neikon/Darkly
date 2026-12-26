# Material Color Utilities

The bundled JavaScript uses Google's [Material Color Utilities 0.3.0](https://www.npmjs.com/package/@material/material-color-utilities/v/0.3.0) under the Apache 2.0 license. License notices are included in the bundle and the license is installed with DMT. Qt evaluates the bundle locally without Node.js.

To regenerate the bundle, make version 0.3.0 of the package available in `node_modules` and run the following command from this directory.

```sh
esbuild material-entry.js --bundle --format=iife --global-name=DmtMaterial \
    --target=es2017 --legal-comments=eof --outfile=material-color-utilities.js
```
