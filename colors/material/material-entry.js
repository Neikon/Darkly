// SPDX-License-Identifier: Apache-2.0
import {
    Hct, MaterialDynamicColors, QuantizerCelebi, SchemeTonalSpot, Score,
} from '@material/material-color-utilities';

export function pickSeed(pixels) {
    // Celebi uses random initial assignments. A fixed sequence keeps the same wallpaper stable.
    const random = Math.random;
    let state = 1;
    Math.random = () => {
        state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
        return state / 0x100000000;
    };
    try {
        return Score.score(QuantizerCelebi.quantize(pixels, 96), {desired: 1})[0];
    } finally {
        Math.random = random;
    }
}

export function scheme(seed, dark) {
    const scheme = new SchemeTonalSpot(Hct.fromInt(seed), dark, 0.0);
    const roles = [
        'surface', 'surfaceContainerLowest', 'surfaceContainerLow', 'surfaceContainer',
        'surfaceContainerHigh', 'surfaceContainerHighest', 'onSurface', 'onSurfaceVariant',
        'primary', 'onPrimary', 'secondary', 'secondaryContainer', 'tertiary', 'error',
    ];
    const palette = {};
    for (const role of roles) {
        palette[role] = MaterialDynamicColors[role].getArgb(scheme);
    }
    return palette;
}
